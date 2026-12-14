#pragma once

#include <stddef.h>
#include <stdint.h>

#include "settings.h"

// A small FAT12 volume in RAM, PIEDALERA, holding SETTINGS.TXT: what a
// computer sees when the pedalboard is plugged in
#define USB_DISK_SECTOR     512
#define USB_DISK_SECTORS    128
#define USB_DISK_SIZE       (USB_DISK_SECTOR * USB_DISK_SECTORS)

// The volume with the settings as text, a few lines of help after the header
void usb_disk_build(uint8_t disk[USB_DISK_SIZE], const settings_t *s);

// SETTINGS.TXT as edited: 0 and the settings if every line is valid, else
// the first bad line's number (see settings_check), or -1 if the file is
// missing
int usb_disk_settings(const uint8_t disk[USB_DISK_SIZE], settings_t *out);
