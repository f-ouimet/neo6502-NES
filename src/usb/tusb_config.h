#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_
/*
 * TinyUSB configuration (USB host). Modelled on the TinyUSB host examples'
 * tusb_config.h (MIT, Copyright (c) 2019 Ha Thach (tinyusb.org)).
 */

#ifdef __cplusplus
extern "C" {
#endif

// Required: define MCU and OS (the Pico SDK passes both on the command line)
#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined
#endif

#define CFG_TUSB_DEBUG 0

// USB Host enabled
#define CFG_TUH_ENABLED 1

// Use hardware USB host port 0 on RP2040
#define BOARD_TUH_RHPORT 0
#define BOARD_TUH_MAX_SPEED OPT_MODE_DEFAULT_SPEED
#define CFG_TUH_MAX_SPEED BOARD_TUH_MAX_SPEED

// Memory alignment for DMA
#define CFG_TUH_MEM_ALIGN __attribute__((aligned(4)))

// Buffer for device enumeration
#define CFG_TUH_ENUMERATION_BUFSIZE 256

// Host class drivers enabled
#define CFG_TUH_HUB 2 // number of hubs
#define CFG_TUH_MSC 1
#define CFG_TUH_CDC 0
#define CFG_TUH_VENDOR 0

// Devices, hubs not included (hubs get their own CFG_TUH_HUB addresses)
#define CFG_TUH_DEVICE_MAX 5

// Mass Storage config
#define CFG_TUH_MSC_MAXLUN 4

// HID interfaces across all devices. A keyboard often has 2 or 3 (boot
// keyboard, media keys, ...), plus one per controller.
#define CFG_TUH_HID 6

#ifdef __cplusplus
}
#endif

#endif /* _TUSB_CONFIG_H_ */
