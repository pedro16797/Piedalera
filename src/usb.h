#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

// The pedalboard as a USB drive with SETTINGS.TXT (usb_disk.h). Core 1 runs
// it; the rest may be called from either core.

// Core 1
void usb_init(void);
void usb_poll(uint32_t now_ms);     // at least every millisecond
void usb_open(const settings_t *s); // the drive appears with these settings

// A computer has it mounted; until then, and after, it plays as usual
bool usb_host(void);

// The drive is open, until the computer lets go
bool usb_opened(void);

// ui_usb_t of the drive (UI_USB_FIRMWARE once a UF2 was copied on), with
// the first bad line for UI_USB_ERROR (0 if the file is missing), and
// whether any edit was saved since it opened
uint8_t usb_status(int *line, bool *saved);
