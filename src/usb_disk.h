#pragma once

#include <stdbool.h>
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

// What the edits to the drive amount to since usb_disk_open
typedef struct {
    settings_t current;     // as last stored
    bool changed;           // stored since the drive opened
    uint8_t status;         // ui_usb_t
    int line;               // first bad line for UI_USB_ERROR, 0 if no file
} usb_edits_t;

// The volume with these settings, and nothing edited yet
void usb_disk_open(uint8_t disk[USB_DISK_SIZE], usb_edits_t *e, const settings_t *s);

// Whether a written block is from a UF2 file, i.e. firmware
bool usb_disk_uf2(const uint8_t *block, uint32_t size);

// After the computer wrote to the drive: true if e->current changed and
// should be stored. Writes that leave the settings as they are (a
// computer's own files, dates, comments) change nothing.
bool usb_disk_check(const uint8_t disk[USB_DISK_SIZE], usb_edits_t *e);
