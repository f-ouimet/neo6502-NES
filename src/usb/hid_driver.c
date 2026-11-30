/*
 * USB HID host callbacks (keyboard test: prints key codes on the UART)
 */

#include <stdio.h>
#include <tusb.h>

static const char *const protocol_names[] = {"none", "keyboard", "mouse"};

void tuh_hid_mount_cb(uint8_t dev_addr, uint8_t instance,
                      uint8_t const *desc_report, uint16_t desc_len) {
  (void)desc_report;
  (void)desc_len;

  uint8_t const protocol = tuh_hid_interface_protocol(dev_addr, instance);
  printf("[HID] mounted: addr=%u instance=%u protocol=%s\n", dev_addr,
         instance, protocol <= HID_ITF_PROTOCOL_MOUSE ? protocol_names[protocol]
                                                      : "?");

  if (!tuh_hid_receive_report(dev_addr, instance))
    printf("[HID] cannot request report: addr=%u instance=%u\n", dev_addr,
           instance);
}

// called when a report is received from the HID device
void tuh_hid_report_received_cb(uint8_t dev_addr, uint8_t instance,
                                uint8_t const *report, uint16_t len) {
  // Keyboards use the 8-byte boot protocol report (TinyUSB's default); other
  // devices (gamepads, mice) send reports of other sizes and layouts
  if (tuh_hid_interface_protocol(dev_addr, instance) ==
          HID_ITF_PROTOCOL_KEYBOARD &&
      len >= sizeof(hid_keyboard_report_t)) {
    hid_keyboard_report_t const *kbd = (hid_keyboard_report_t const *)report;
    for (unsigned i = 0; i < TU_ARRAY_SIZE(kbd->keycode); i++) {
      if (kbd->keycode[i])
        printf("[HID] Keycode: 0x%02X (modifier: 0x%02X)\n", kbd->keycode[i],
               kbd->modifier);
    }
  }

  // Continue receiving
  if (!tuh_hid_receive_report(dev_addr, instance))
    printf("[HID] cannot request report: addr=%u instance=%u\n", dev_addr,
           instance);
}

// Called when a HID device is unmounted
void tuh_hid_umount_cb(uint8_t dev_addr, uint8_t instance) {
  printf("[HID] unmounted: addr=%u instance=%u\n", dev_addr, instance);
}
