#include <string.h>

#include "battery.h"
#include "input.h"
#include "settings.h"

#define HEADER "# piedalera-config v1"

typedef enum { T_U8, T_I8, T_U16, T_BOOL, T_NAME } type_t;

typedef struct {
    const char *name;
    uint16_t offset;
    uint8_t type;
    int16_t min, max, def;
    const char *const *names;   // T_NAME: value names, 0 to max
} field_t;

#define F(key, member, type, min, max, def) \
    { key, offsetof(settings_t, member), type, min, max, def, NULL }

// A uint8_t stored as the index of its name
#define N(key, member, names, count, def) \
    { key, offsetof(settings_t, member), T_NAME, 0, (count) - 1, def, names }

// Indexed by pull_t
static const char *const PULL_NAMES[] = { "none", "up", "down" };

// Indexed by display_transpose
static const char *const TRANSPOSE_NAMES[] = { "key", "number" };

// Indexed by keys_alternative
static const char *const ALTERNATIVE_NAMES[] = { "chord", "scale" };

static const field_t FIELDS[] = {
    F("display.width",      display_width,      T_U8,   64,  128,  128),
    F("display.height",     display_height,     T_U8,   32,   64,   32),
    F("display.col_offset", display_col_offset, T_U8,    0,    4,    4),
    F("display.brightness", display_brightness, T_U8,    0,  255,   15),
    F("display.splash",     display_splash,     T_BOOL,  0,    1,    1),
    F("display.dim_s",      display_dim_s,      T_U16,   0, 3600,   60),
    F("display.off_s",      display_off_s,      T_U16,   0, 3600,  300),
    N("display.transpose",  display_transpose,  TRANSPOSE_NAMES, 2, 0),
    F("midi.channel",       midi_channel,       T_U8,    1,   16,    1),
    F("midi.velocity",      midi_velocity,      T_U8,    1,  127,   95),
    F("midi.transpose",     midi_transpose,     T_I8,  -12,   12,    0),
    F("octave.min",         octave_min,         T_U8,    0,    8,    0),
    F("octave.max",         octave_max,         T_U8,    0,    8,    7),
    F("octave.current",     octave_current,     T_U8,    0,    8,    3),
    F("octave.delay_ms",    octave_delay_ms,    T_U16,   0,  900,  100),
    F("octave.repeat_ms",   octave_repeat_ms,   T_U16,  50, 5000,  500),
    F("keys.active_low",    keys_active_low,    T_BOOL,  0,    1,    1),
    N("keys.pull",          keys_pull,          PULL_NAMES, 3, PULL_NONE),
    F("keys.debounce_ms",   keys_debounce_ms,   T_U8,    0,   50,    5),
    N("keys.alternative",   keys_alternative,   ALTERNATIVE_NAMES, 2, 0),
    F("power.sleep_s",      power_sleep_s,      T_U16,   0, 7200,  600),
    N("power.battery",      power_battery,      BATTERY_NAMES, BATTERY_TYPES, BATTERY_LIION),
    F("power.cells",        power_cells,        T_U8,    1,    4,    1),
    F("power.drop_mv",      power_drop_mv,      T_U16,   0, 1000,  300),
    F("expression.enabled", expression_enabled, T_BOOL,  0,    1,    0),
    F("expression.cc",      expression_cc,      T_U8,    0,  119,   11),
    F("expression.invert",  expression_invert,  T_BOOL,  0,    1,    0),
    F("expression.min",     expression_min,     T_U16,   0, 4095, 4095),
    F("expression.max",     expression_max,     T_U16,   0, 4095,    0),
};

#define FIELD_COUNT (sizeof(FIELDS) / sizeof(FIELDS[0]))

// keys.pins: the GPIO of each pedal from C upwards, any order of these. E'
// to G' are on KEY1 pins 07, 05, 03 and 01 (docs/hardware.md).
static const uint8_t DEFAULT_KEY_PINS[KEY_COUNT] = {
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, // C .. B
    12, 13, 14, 15, 22, 21, 20, 19,                 // C' .. G'
};
#define KEY_PINS_MASK   0x0078FFFFu     // GP0-15, GP19-22

static void set(settings_t *s, const field_t *f, int v) {
    uint8_t *p = (uint8_t *)s + f->offset;
    switch (f->type) {
    case T_U16:  *(uint16_t *)p = (uint16_t)v; break;
    case T_I8:   *(int8_t *)p = (int8_t)v; break;
    case T_BOOL: *(bool *)p = v != 0; break;
    default:     *p = (uint8_t)v; break;
    }
}

static int get(const settings_t *s, const field_t *f) {
    const uint8_t *p = (const uint8_t *)s + f->offset;
    switch (f->type) {
    case T_U16:  return *(const uint16_t *)p;
    case T_I8:   return *(const int8_t *)p;
    case T_BOOL: return *(const bool *)p;
    default:     return *p;
    }
}

void settings_defaults(settings_t *s) {
    memset(s, 0, sizeof(*s));
    for (size_t i = 0; i < FIELD_COUNT; i++) {
        set(s, &FIELDS[i], FIELDS[i].def);
    }
    memcpy(s->keys_pins, DEFAULT_KEY_PINS, KEY_COUNT);
}

static bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static bool equals(const char *a, size_t len, const char *b) {
    return strlen(b) == len && memcmp(a, b, len) == 0;
}

// Decimal integer with optional sign, nothing else
static bool parse_int(const char *v, size_t len, int *out) {
    size_t i = 0;
    bool neg = false;
    if (len && (v[0] == '-' || v[0] == '+')) {
        neg = v[0] == '-';
        i = 1;
    }
    if (i == len || len - i > 5) {
        return false;
    }
    int n = 0;
    for (; i < len; i++) {
        if (v[i] < '0' || v[i] > '9') {
            return false;
        }
        n = n * 10 + (v[i] - '0');
    }
    *out = neg ? -n : n;
    return true;
}

static bool parse_value(const field_t *f, const char *v, size_t len, int *out) {
    if (f->type == T_BOOL) {
        if (equals(v, len, "true"))  { *out = 1; return true; }
        if (equals(v, len, "false")) { *out = 0; return true; }
        return false;
    }
    if (f->type == T_NAME) {
        for (int i = 0; i <= f->max; i++) {
            if (equals(v, len, f->names[i])) { *out = i; return true; }
        }
        return false;
    }
    return parse_int(v, len, out) && *out >= f->min && *out <= f->max;
}

// The integer in lo..hi at the start of *v, moving past it and its spaces
static bool next_int(const char **v, size_t *len, int lo, int hi, int *out) {
    size_t word = 0;
    while (word < *len && !is_space((*v)[word])) word++;
    if (!parse_int(*v, word, out) || *out < lo || *out > hi) {
        return false;
    }
    while (word < *len && is_space((*v)[word])) word++;
    *v += word;
    *len -= word;
    return true;
}

// One GPIO per pedal, each pedal GPIO once
static bool parse_pins(uint8_t out[KEY_COUNT], const char *v, size_t len) {
    uint8_t pins[KEY_COUNT];
    uint32_t used = 0;
    for (int i = 0; i < KEY_COUNT; i++) {
        int n;
        if (!next_int(&v, &len, 0, 31, &n) || !(KEY_PINS_MASK >> n & 1) || used >> n & 1) {
            return false;
        }
        used |= 1u << n;
        pins[i] = n;
    }
    if (len) {
        return false;
    }
    memcpy(out, pins, KEY_COUNT);
    return true;
}

// False if the line is neither blank nor a known key with a valid value
static bool parse_line(settings_t *s, const char *line, size_t len) {
    // Strip comments and surrounding spaces
    const char *hash = memchr(line, '#', len);
    if (hash) {
        len = hash - line;
    }
    const char *eq = memchr(line, '=', len);
    if (!eq) {
        while (len && is_space(line[len - 1])) len--;
        return len == 0;
    }
    const char *k = line, *k_end = eq;
    const char *v = eq + 1, *v_end = line + len;
    while (k < k_end && is_space(*k)) k++;
    while (k_end > k && is_space(k_end[-1])) k_end--;
    while (v < v_end && is_space(*v)) v++;
    while (v_end > v && is_space(v_end[-1])) v_end--;

    if (equals(k, k_end - k, "keys.pins")) {
        return parse_pins(s->keys_pins, v, v_end - v);
    }
    for (size_t i = 0; i < FIELD_COUNT; i++) {
        int value;
        if (equals(k, k_end - k, FIELDS[i].name)) {
            if (!parse_value(&FIELDS[i], v, v_end - v, &value)) {
                return false;
            }
            set(s, &FIELDS[i], value);
            return true;
        }
    }
    return false;
}

// Parses lines into s up to the first bad one; its number from 1, or 0
static int first_bad_line(settings_t *s, const char *text, size_t len) {
    int n = 1;
    for (size_t pos = 0; pos < len; n++) {
        const char *nl = memchr(text + pos, '\n', len - pos);
        size_t line_len = nl ? (size_t)(nl - text) - pos : len - pos;
        if (!parse_line(s, text + pos, line_len)) {
            return n;
        }
        pos += line_len + 1;
    }
    return 0;
}

static bool has_header(const char *text, size_t len) {
    size_t header = strlen(HEADER);
    return len >= header && memcmp(text, HEADER, header) == 0;
}

int settings_check(const char *text, size_t len) {
    const char *end = memchr(text, '\0', len);
    if (end) {
        len = end - text;
    }
    if (!has_header(text, len)) {
        return 1;
    }
    settings_t s;
    settings_defaults(&s);
    return first_bad_line(&s, text, len);
}

bool settings_parse(settings_t *s, const char *text, size_t len) {
    settings_defaults(s);
    const char *end = memchr(text, '\0', len);
    if (end) {
        len = end - text;
    }
    if (!has_header(text, len)) {
        return false;
    }
    // Bad lines are skipped
    for (size_t pos = 0; pos < len;) {
        const char *nl = memchr(text + pos, '\n', len - pos);
        size_t line_len = nl ? (size_t)(nl - text) - pos : len - pos;
        parse_line(s, text + pos, line_len);
        pos += line_len + 1;
    }

    // Cross-field rules, same as the tool
    settings_t d;
    settings_defaults(&d);
    if (s->display_height % 8) {
        s->display_height = d.display_height;
    }
    if (s->display_width + s->display_col_offset > 132) {
        s->display_width = d.display_width;
        s->display_col_offset = d.display_col_offset;
    }
    if (s->octave_min > s->octave_max) {
        s->octave_min = d.octave_min;
        s->octave_max = d.octave_max;
    }
    if (s->octave_current < s->octave_min) s->octave_current = s->octave_min;
    if (s->octave_current > s->octave_max) s->octave_current = s->octave_max;
    return true;
}

static size_t append(char *out, size_t size, size_t pos, const char *str) {
    while (*str && pos + 1 < size) {
        out[pos++] = *str++;
    }
    return pos;
}

// Decimal, right-aligned in num; returns where it starts
static const char *decimal(char num[8], int v) {
    char *p = num + 7;
    unsigned n = v < 0 ? -v : v;
    *p = '\0';
    do { *--p = '0' + n % 10; n /= 10; } while (n);
    if (v < 0) *--p = '-';
    return p;
}

size_t settings_format(const settings_t *s, char *out, size_t size) {
    size_t pos = append(out, size, 0, HEADER "\n");
    for (size_t i = 0; i < FIELD_COUNT; i++) {
        const field_t *f = &FIELDS[i];
        int v = get(s, f);
        char num[8];
        const char *value = num;
        if (f->type == T_BOOL) {
            value = v ? "true" : "false";
        } else if (f->type == T_NAME) {
            value = f->names[v <= f->max ? v : f->def];
        } else {
            value = decimal(num, v);
        }
        pos = append(out, size, pos, f->name);
        pos = append(out, size, pos, " = ");
        pos = append(out, size, pos, value);
        pos = append(out, size, pos, "\n");
    }
    pos = append(out, size, pos, "keys.pins =");
    for (int i = 0; i < KEY_COUNT; i++) {
        char num[8];
        pos = append(out, size, pos, " ");
        pos = append(out, size, pos, decimal(num, s->keys_pins[i]));
    }
    pos = append(out, size, pos, "\n");
    out[pos] = '\0';
    return pos;
}
