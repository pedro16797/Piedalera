#include <string.h>

#include "ui.h"
#include "usb_disk.h"

// Boot sector, one FAT, the root directory, then one sector per cluster
#define FAT_SECTOR      1
#define ROOT_SECTOR     2
#define ROOT_ENTRIES    64
#define DATA_SECTOR     (ROOT_SECTOR + ROOT_ENTRIES * 32 / USB_DISK_SECTOR)
#define CLUSTERS        (USB_DISK_SECTORS - DATA_SECTOR)
#define FAT_END         0xFFF

#define ATTR_VOLUME     0x08
#define ATTR_DIRECTORY  0x10
#define ATTR_LONG_NAME  0x0F

static const char LABEL[11] = "PIEDALERA  ";
static const char FILE_NAME[11] = "SETTINGSTXT";

// After the header line, so the header stays first
static const char HELP[] =
    "# Change a value after its \"=\", save, then unplug the pedalboard.\n"
    "# Every setting is explained in docs/configuration.md.\n";

static void put16(uint8_t *p, unsigned v) {
    p[0] = v;
    p[1] = v >> 8;
}

static unsigned get16(const uint8_t *p) {
    return p[0] | p[1] << 8;
}

static unsigned fat_get(const uint8_t *fat, unsigned n) {
    unsigned v = get16(fat + n * 3 / 2);
    return n & 1 ? v >> 4 : v & 0xFFF;
}

static void fat_set(uint8_t *fat, unsigned n, unsigned v) {
    uint8_t *p = fat + n * 3 / 2;
    unsigned old = get16(p);
    put16(p, n & 1 ? (old & 0x000F) | v << 4 : (old & 0xF000) | v);
}

void usb_disk_build(uint8_t disk[USB_DISK_SIZE], const settings_t *s) {
    memset(disk, 0, USB_DISK_SIZE);

    uint8_t *boot = disk;
    memcpy(boot, "\xEB\x3C\x90" "MSDOS5.0", 11);
    put16(boot + 11, USB_DISK_SECTOR);
    boot[13] = 1;                       // sectors per cluster
    put16(boot + 14, FAT_SECTOR);       // reserved sectors
    boot[16] = 1;                       // FATs
    put16(boot + 17, ROOT_ENTRIES);
    put16(boot + 19, USB_DISK_SECTORS);
    boot[21] = 0xF8;                    // fixed disk
    put16(boot + 22, ROOT_SECTOR - FAT_SECTOR);
    put16(boot + 24, 1);                // sectors per track
    put16(boot + 26, 1);                // heads
    boot[36] = 0x80;                    // drive number
    boot[38] = 0x29;                    // extended boot signature
    memcpy(boot + 39, "PDLR", 4);       // volume serial
    memcpy(boot + 43, LABEL, 11);
    memcpy(boot + 54, "FAT12   ", 8);
    boot[510] = 0x55;
    boot[511] = 0xAA;

    // The text: header, help, then the rest
    char *text = (char *)disk + DATA_SECTOR * USB_DISK_SECTOR;
    size_t max = CLUSTERS * USB_DISK_SECTOR;
    size_t len = settings_format(s, text, max);
    char *nl = memchr(text, '\n', len);
    size_t help = strlen(HELP);
    if (nl && len + help < max) {
        nl++;
        memmove(nl + help, nl, len - (nl - text));
        memcpy(nl, HELP, help);
        len += help;
    }
    text[len] = '\0';

    uint8_t *fat = disk + FAT_SECTOR * USB_DISK_SECTOR;
    fat_set(fat, 0, 0xFF8);
    fat_set(fat, 1, FAT_END);
    unsigned clusters = (len + USB_DISK_SECTOR - 1) / USB_DISK_SECTOR;
    for (unsigned c = 0; c < clusters; c++) {
        fat_set(fat, 2 + c, c + 1 < clusters ? 3 + c : FAT_END);
    }

    uint8_t *root = disk + ROOT_SECTOR * USB_DISK_SECTOR;
    memcpy(root, LABEL, 11);
    root[11] = ATTR_VOLUME;
    uint8_t *file = root + 32;
    memcpy(file, FILE_NAME, 11);
    put16(file + 24, (2026 - 1980) << 9 | 1 << 5 | 1);     // 1 Jan 2026
    put16(file + 18, get16(file + 24));
    put16(file + 26, clusters ? 2 : 0);
    put16(file + 28, len);
    put16(file + 30, len >> 16);
}

int usb_disk_settings(const uint8_t disk[USB_DISK_SIZE], settings_t *out) {
    static char text[SETTINGS_TEXT_MAX * 2];
    const uint8_t *fat = disk + FAT_SECTOR * USB_DISK_SECTOR;
    const uint8_t *root = disk + ROOT_SECTOR * USB_DISK_SECTOR;
    for (int i = 0; i < ROOT_ENTRIES; i++) {
        const uint8_t *e = root + i * 32;
        if (e[0] == 0) {
            break;
        }
        if (e[0] == 0xE5 || e[11] == ATTR_LONG_NAME ||
            (e[11] & (ATTR_VOLUME | ATTR_DIRECTORY)) || memcmp(e, FILE_NAME, 11)) {
            continue;
        }
        // Follow its clusters, never further than the disk holds
        size_t size = get16(e + 28) | (size_t)get16(e + 30) << 16;
        if (size > sizeof(text)) {
            size = sizeof(text);
        }
        size_t len = 0;
        unsigned c = get16(e + 26);
        for (int n = 0; len < size && n < CLUSTERS; n++) {
            if (c < 2 || c >= 2 + CLUSTERS) {
                break;
            }
            size_t part = size - len < USB_DISK_SECTOR ? size - len : USB_DISK_SECTOR;
            memcpy(text + len, disk + (DATA_SECTOR + c - 2) * USB_DISK_SECTOR, part);
            len += part;
            c = fat_get(fat, c);
        }
        int bad = settings_check(text, len);
        if (!bad) {
            settings_parse(out, text, len);
        }
        return bad;
    }
    return -1;
}

bool usb_disk_uf2(const uint8_t *block, uint32_t size) {
    // The UF2 start magic numbers, little endian
    static const uint8_t MAGIC[8] = { 'U', 'F', '2', '\n', 0x57, 0x51, 0x5D, 0x9E };
    return size >= sizeof(MAGIC) && memcmp(block, MAGIC, sizeof(MAGIC)) == 0;
}

void usb_disk_open(uint8_t disk[USB_DISK_SIZE], usb_edits_t *e, const settings_t *s) {
    usb_disk_build(disk, s);
    e->current = *s;
    e->changed = false;
    e->status = UI_USB_CONNECTED;
    e->line = 0;
}

bool usb_disk_check(const uint8_t disk[USB_DISK_SIZE], usb_edits_t *e) {
    static settings_t s;
    int line = usb_disk_settings(disk, &s);
    if (line) {
        e->status = UI_USB_ERROR;
        e->line = line < 0 ? 0 : line;
        return false;
    }
    bool differs = memcmp(&s, &e->current, sizeof(s)) != 0;
    if (differs) {
        e->current = s;
        e->changed = true;
    }
    e->status = e->changed ? UI_USB_SAVED : UI_USB_CONNECTED;
    return differs;
}
