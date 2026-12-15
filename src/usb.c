#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"
#include "ui.h"
#include "usb.h"
#include "usb_disk.h"

// pid.codes test IDs, until the project has its own
#define USB_VID         0x1209
#define USB_PID         0x0001

// Edits are checked once the computer stops writing for this long
#define WRITE_QUIET_MS  500

static uint8_t disk[USB_DISK_SIZE];
static volatile bool opened;
static volatile bool host;
static usb_edits_t edits;
static volatile uint8_t status;
static volatile int bad_line;
static volatile bool saved;
static volatile bool firmware;
static bool written;
static uint32_t written_at;

// Descriptors

static const tusb_desc_device_t DEVICE = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

#define CONFIG_LEN (TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN)

static const uint8_t CONFIGURATION[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_LEN, 0, 100),
    TUD_MSC_DESCRIPTOR(0, 0, 0x01, 0x81, 64),
};

static const char *const STRINGS[] = { "Piedalera", "Piedalera" };

const uint8_t *tud_descriptor_device_cb(void) {
    return (const uint8_t *)&DEVICE;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return CONFIGURATION;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t out[1 + 2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    const char *str;
    int len;
    if (index == 0) {
        out[1] = 0x0409;    // English
        len = 1;
    } else {
        if (index == 3) {
            pico_get_unique_board_id_string(serial, sizeof(serial));
            str = serial;
        } else if (index - 1 < 2) {
            str = STRINGS[index - 1];
        } else {
            return NULL;
        }
        len = strlen(str);
        for (int i = 0; i < len; i++) {
            out[1 + i] = str[i];
        }
    }
    out[0] = TUSB_DESC_STRING << 8 | (2 * len + 2);
    return out;
}

// Mass storage: the volume in RAM, not ready until usb_open

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8], uint8_t product_id[16],
                        uint8_t product_rev[4]) {
    (void)lun;
    memcpy(vendor_id, "Piedaler", 8);
    memcpy(product_id, "Settings        ", 16);
    memcpy(product_rev, "1.0 ", 4);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (!opened) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3A, 0x00);
    }
    return opened;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size) {
    (void)lun;
    *block_count = USB_DISK_SECTORS;
    *block_size = USB_DISK_SECTOR;
}

static int32_t transfer(uint32_t lba, uint32_t offset, uint32_t size) {
    return opened && lba < USB_DISK_SECTORS &&
           lba * USB_DISK_SECTOR + offset + size <= USB_DISK_SIZE ? (int32_t)size : -1;
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer,
                          uint32_t size) {
    (void)lun;
    int32_t n = transfer(lba, offset, size);
    if (n > 0) {
        memcpy(buffer, disk + lba * USB_DISK_SECTOR + offset, n);
    }
    return n;
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer,
                           uint32_t size) {
    (void)lun;
    // Too big to fit, so caught before it is turned down
    if (opened && offset == 0 && usb_disk_uf2(buffer, size)) {
        firmware = true;
    }
    int32_t n = transfer(lba, offset, size);
    if (n > 0) {
        memcpy(disk + lba * USB_DISK_SECTOR + offset, buffer, n);
        written = true;
        written_at = to_ms_since_boot(get_absolute_time());
    }
    return n;
}

int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t scsi_cmd[16], void *buffer,
                        uint16_t size) {
    (void)scsi_cmd;
    (void)buffer;
    (void)size;
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0x00);
    return -1;
}

// Checks SETTINGS.TXT and stores it if every line is valid and the
// settings changed
static void check(void) {
    written = false;
    if (usb_disk_check(disk, &edits)) {
        settings_save(&edits.current);
    }
    bad_line = edits.line;
    saved = edits.changed;
    status = edits.status;
}

// Ejected: whatever was written last counts
bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power_condition, bool start,
                           bool load_eject) {
    (void)lun;
    (void)power_condition;
    if (load_eject && !start && written) {
        check();
    }
    return true;
}

void usb_init(void) {
    tud_init(0);
}

void usb_poll(uint32_t now) {
    tud_task();
    host = tud_mounted() && !tud_suspended();
    if (!host) {
        opened = false;
    } else if (written && (int32_t)(now - written_at) >= WRITE_QUIET_MS) {
        check();
    }
}

void usb_open(const settings_t *s) {
    usb_disk_open(disk, &edits, s);
    written = false;
    saved = false;
    firmware = false;
    status = edits.status;
    opened = true;
}

bool usb_opened(void) {
    return opened;
}

bool usb_host(void) {
    return host;
}

uint8_t usb_status(int *line, bool *was_saved) {
    *line = bad_line;
    *was_saved = saved;
    return firmware ? UI_USB_FIRMWARE : status;
}
