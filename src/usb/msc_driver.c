/*
 * USB mass storage (MSC) host: FatFs disk I/O over TinyUSB.
 *
 * Based on:
 *  - TinyUSB examples/host/msc_file_explorer/src/msc_app.c
 *    (https://github.com/hathach/tinyusb)
 *  - usb_storage.cpp by Veselin Sladkov, from the Neo6502 firmware
 *    (https://github.com/paulscottrobson/neo6502-firmware,
 *    core/firmware/sources/hardware/storage/usb_storage.cpp)
 * Modified for neo6502-NES by Felix Ouimet: drives mounted from the main loop
 * instead of inside a TinyUSB callback, transfer errors reported, transfers
 * split under 64 KiB, bounded recursive file listing.
 *
 * Copyright (c) 2019 Ha Thach (tinyusb.org)
 * Copyright (c) 2023 paulscottrobson
 *
 * The MIT License (MIT)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "msc_driver.h"

#include "ff.h"
// then include diskio
#include "diskio.h"

#include <inttypes.h>
#include <stdio.h>
#include <tusb.h>

#if FF_FS_RPATH < 1
#error "msc_driver.c needs FF_FS_RPATH >= 1 in ffconf.h (for f_chdrive)"
#endif

#define MSC_LUN 0
#define LIST_MAX_DEPTH 3 // sub-directory levels shown by list_files()

typedef enum {
  VOL_FREE,    // no device
  VOL_INQUIRY, // device attached, SCSI inquiry running
  VOL_MOUNT,   // ready for f_mount() in msc_task()
  VOL_MOUNTED, // file system mounted
  VOL_FAILED,  // no usable file system; freed when the device is removed
  VOL_EJECTED, // removed while mounted; f_unmount() pending in msc_task()
} vol_state_t;

// FatFs drive N: is backed by the USB device at vol_dev_addr[N]. USB addresses
// go up to CFG_TUH_DEVICE_MAX + CFG_TUH_HUB, so they cannot be used as drive
// numbers directly: drives are handed out as devices are attached.
static FATFS vol_fatfs[FF_VOLUMES];
static volatile vol_state_t vol_state[FF_VOLUMES];
static volatile uint8_t vol_dev_addr[FF_VOLUMES]; // 0 = none
static volatile bool vol_busy[FF_VOLUMES];        // transfer in progress
static volatile bool vol_ok[FF_VOLUMES];          // last transfer succeeded
static scsi_inquiry_resp_t vol_inquiry[FF_VOLUMES];

//--------------------------------------------------------------------+
// TinyUSB callbacks (run inside tuh_task(): no FatFs calls here)
//--------------------------------------------------------------------+

static bool inquiry_complete_cb(uint8_t dev_addr,
                                tuh_msc_complete_data_t const *cb_data) {
  BYTE const pdrv = (BYTE)cb_data->user_arg;
  if (vol_state[pdrv] != VOL_INQUIRY || vol_dev_addr[pdrv] != dev_addr)
    return false; // removed meanwhile

  if (cb_data->csw->status != 0) {
    printf("[MSC] inquiry failed: addr=%u\n", dev_addr);
    vol_state[pdrv] = VOL_FAILED;
    return false;
  }

  // Print out Vendor ID, Product ID, Rev and capacity
  scsi_inquiry_resp_t const *inq = &vol_inquiry[pdrv];
  uint32_t const block_count =
      tuh_msc_get_block_count(dev_addr, cb_data->cbw->lun);
  uint32_t const block_size =
      tuh_msc_get_block_size(dev_addr, cb_data->cbw->lun);
  printf("[MSC] %.8s %.16s rev %.4s\n", inq->vendor_id, inq->product_id,
         inq->product_rev);
  printf("[MSC] Disk Size: %" PRIu32 " MB (%" PRIu32 " blocks of %" PRIu32
         " bytes)\n",
         (uint32_t)((uint64_t)block_count * block_size / (1024 * 1024)),
         block_count, block_size);

  vol_state[pdrv] = VOL_MOUNT;
  return true;
}

void tuh_msc_mount_cb(uint8_t dev_addr) {
  int pdrv = -1;
  for (int i = 0; i < FF_VOLUMES && pdrv < 0; i++) {
    if (vol_state[i] == VOL_FREE)
      pdrv = i;
  }
  if (pdrv < 0) {
    printf("[MSC] no free drive for device addr=%u\n", dev_addr);
    return;
  }

  printf("[MSC] Mass storage device mounted: addr=%u -> drive %d:\n",
         dev_addr, pdrv);
  vol_dev_addr[pdrv] = dev_addr;
  vol_state[pdrv] = VOL_INQUIRY;
  if (!tuh_msc_inquiry(dev_addr, MSC_LUN, &vol_inquiry[pdrv],
                       inquiry_complete_cb, (uintptr_t)pdrv)) {
    printf("[MSC] cannot start inquiry: addr=%u\n", dev_addr);
    vol_state[pdrv] = VOL_FAILED;
  }
}

void tuh_msc_umount_cb(uint8_t dev_addr) {
  printf("[MSC] Mass storage device unmounted: addr=%u\n", dev_addr);
  for (BYTE pdrv = 0; pdrv < FF_VOLUMES; pdrv++) {
    if (vol_state[pdrv] == VOL_FREE || vol_dev_addr[pdrv] != dev_addr)
      continue;
    vol_dev_addr[pdrv] = 0;
    vol_busy[pdrv] = false; // end any wait_for_disk_io() on this drive
    vol_state[pdrv] = vol_state[pdrv] == VOL_MOUNTED ? VOL_EJECTED : VOL_FREE;
  }
}

//--------------------------------------------------------------------+
// FatFs disk I/O (diskio.h)
//--------------------------------------------------------------------+

static void wait_for_disk_io(BYTE pdrv) {
  // cleared by disk_io_complete(), or by tuh_msc_umount_cb() if unplugged
  while (vol_busy[pdrv]) {
    tuh_task();
  }
}

static bool disk_io_complete(uint8_t dev_addr,
                             tuh_msc_complete_data_t const *cb_data) {
  (void)dev_addr;
  BYTE const pdrv = (BYTE)cb_data->user_arg;
  vol_ok[pdrv] = cb_data->csw->status == 0;
  vol_busy[pdrv] = false;
  return true;
}

static DRESULT disk_transfer(BYTE pdrv, bool write, BYTE *buff, LBA_t sector,
                             UINT count) {
  if (pdrv >= FF_VOLUMES)
    return RES_PARERR;
  uint8_t const dev_addr = vol_dev_addr[pdrv];
  if (dev_addr == 0)
    return RES_NOTRDY;
  uint32_t const block_size = tuh_msc_get_block_size(dev_addr, MSC_LUN);
  if (block_size == 0 || block_size > UINT16_MAX)
    return RES_ERROR;

  // TinyUSB moves at most 65535 bytes per transfer (a 64 KiB cluster would
  // wrap to 0)
  UINT const max_blocks = UINT16_MAX / block_size;
  while (count > 0) {
    UINT const n = count < max_blocks ? count : max_blocks;
    vol_busy[pdrv] = true;
    vol_ok[pdrv] = false;
    bool const started =
        write ? tuh_msc_write10(dev_addr, MSC_LUN, buff, sector, (uint16_t)n,
                                disk_io_complete, pdrv)
              : tuh_msc_read10(dev_addr, MSC_LUN, buff, sector, (uint16_t)n,
                               disk_io_complete, pdrv);
    if (!started) {
      vol_busy[pdrv] = false;
      return RES_ERROR;
    }
    wait_for_disk_io(pdrv);
    if (!vol_ok[pdrv])
      return RES_ERROR;
    buff += n * block_size;
    sector += n;
    count -= n;
  }
  return RES_OK;
}

DSTATUS disk_status(BYTE pdrv) {
  if (pdrv >= FF_VOLUMES)
    return STA_NOINIT | STA_NODISK;
  uint8_t const dev_addr = vol_dev_addr[pdrv];
  return (dev_addr && tuh_msc_mounted(dev_addr)) ? 0 : STA_NOINIT | STA_NODISK;
}

DSTATUS disk_initialize(BYTE pdrv) {
  return disk_status(pdrv); // nothing to do, TinyUSB set the device up
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
  return disk_transfer(pdrv, false, buff, sector, count);
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
  // only read by tuh_msc_write10()
  return disk_transfer(pdrv, true, (BYTE *)buff, sector, count);
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
  if (pdrv >= FF_VOLUMES)
    return RES_PARERR;
  uint8_t const dev_addr = vol_dev_addr[pdrv];
  if (dev_addr == 0)
    return RES_NOTRDY;
  switch (cmd) {
  case CTRL_SYNC:
    return RES_OK; // transfers are blocking
  case GET_SECTOR_COUNT:
    *((LBA_t *)buff) = (LBA_t)tuh_msc_get_block_count(dev_addr, MSC_LUN);
    return RES_OK;
  case GET_SECTOR_SIZE:
    *((WORD *)buff) = (WORD)tuh_msc_get_block_size(dev_addr, MSC_LUN);
    return RES_OK;
  case GET_BLOCK_SIZE:
    *((DWORD *)buff) = 1; // 1 sector
    return RES_OK;
  default:
    return RES_PARERR;
  }
}

//--------------------------------------------------------------------+
// Main loop side
//--------------------------------------------------------------------+

static char list_path[256];
static FILINFO list_fno; // shared by all levels: only used before recursing

// list_path holds the directory (len characters); sub-directories are appended
// to it in place so each level only costs a DIR on the stack
static void list_dir(size_t len, unsigned depth) {
  DIR dir;
  FRESULT res = f_opendir(&dir, list_path);
  if (res != FR_OK) {
    printf("[MSC] Failed to open directory %s (error %d)\n", list_path, res);
    return;
  }

  while (f_readdir(&dir, &list_fno) == FR_OK && list_fno.fname[0] != 0) {
    bool const is_dir = list_fno.fattrib & AM_DIR;
    printf("%s %s/%s\n", is_dir ? "[DIR ]" : "[FILE]", list_path,
           list_fno.fname);
    if (!is_dir || depth >= LIST_MAX_DEPTH)
      continue;

    int const n = snprintf(list_path + len, sizeof(list_path) - len, "/%s",
                           list_fno.fname);
    if (n > 0 && len + (size_t)n < sizeof(list_path))
      list_dir(len + (size_t)n, depth + 1); // recurse
    list_path[len] = '\0';
  }

  f_closedir(&dir);
}

// List the files on a drive ("0:"), LIST_MAX_DEPTH sub-directories deep
static void list_files(const char *drive) {
  int const n = snprintf(list_path, sizeof(list_path), "%s", drive);
  list_dir((size_t)n, 0);
  printf("[MSC] Reached end of files on %s\n", drive);
}

void msc_task(void) {
  for (BYTE pdrv = 0; pdrv < FF_VOLUMES; pdrv++) {
    char const drive[3] = {(char)('0' + pdrv), ':', '\0'};

    if (vol_state[pdrv] == VOL_EJECTED) {
      f_unmount(drive);
      vol_state[pdrv] = VOL_FREE;
    } else if (vol_state[pdrv] == VOL_MOUNT) {
      FRESULT const res = f_mount(&vol_fatfs[pdrv], drive, 1);
      if (vol_state[pdrv] != VOL_MOUNT) {
        f_unmount(drive); // unplugged during the mount
        continue;
      }
      if (res != FR_OK) {
        printf("[MSC] No FAT file system on %s (error %d)\n", drive, res);
        f_unmount(drive);
        vol_state[pdrv] = VOL_FAILED;
        continue;
      }
      vol_state[pdrv] = VOL_MOUNTED;
      printf("[MSC] %s mounted\n", drive);
      f_chdrive(drive);
      list_files(drive);
    }
  }
}
