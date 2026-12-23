#include "engine.h"

#include <string.h>

enum { STEPS = 8, MAX_MV = 5000, PULSE_MS = 10, FLASH_MS = 100 };
enum { SAMPLE_IN = 0xfffe, SAMPLE_PARAM = 0xffff };

typedef struct {
    uint16_t steps[STEPS]; // literal millivolts or one of the two sample tokens
    uint16_t held_mv;
    uint8_t length;
    uint8_t position; // 0 = waiting for first clock, otherwise 1..length
    uint32_t last_clock;
} lane_t;

static const lane_t defaults[4] = {
    { .steps = { 500, 1000, 1500, 2000 }, .length = 4 },
    { .steps = { 2000, 500, 1000 }, .length = 3 },
    { .steps = { 750, 1250, 750, 2250, 1500 }, .length = 5 },
    { .steps = { 2500, 250 }, .length = 2 },
};
static lane_t lanes[4];
static uint16_t input, param;
static uint8_t tr;
static uint8_t recent;
static uint32_t last_edge[8];
static char edit[57]; // "(lane 1" + eight " param" tokens + ")" and NUL
static uint8_t used;
static const char *message;

void tt2_init(void) {
    memcpy(lanes, defaults, sizeof lanes);
    tt2_adc(0, 0);
    tr = recent = used = 0;
    message = "1-4 step   5-8 reset";
}

void tt2_adc(uint16_t in_raw, uint16_t param_raw) {
    input = in_raw;
    param = param_raw;
}

static uint16_t sample(uint16_t step) {
    if (step != SAMPLE_IN && step != SAMPLE_PARAM) return step;
    unsigned raw = step == SAMPLE_IN ? input : param;
    return (raw * MAX_MV + 2047) / 4095;
}

void tt2_edges(uint8_t rising, uint32_t now) {
    recent |= rising;
    for (unsigned i = 0; i < 8; ++i)
        if (rising & (1u << i)) last_edge[i] = now;

    for (unsigned i = 0; i < 4; ++i) {
        lane_t *lane = &lanes[i];
        // Reset first so a simultaneous clock plays the downbeat.
        if (rising & (16u << i)) {
            lane->position = 0;
            lane->held_mv = 0;
            tr &= ~(1u << i);
        }
        if (rising & (1u << i)) {
            if (++lane->position > lane->length) lane->position = 1;
            lane->held_mv = sample(lane->steps[lane->position - 1]);
            lane->last_clock = now;
            tr |= 1u << i;
        }
    }
}

void tt2_tick(uint32_t now) {
    for (unsigned i = 0; i < 4; ++i)
        if (now - lanes[i].last_clock >= PULSE_MS) tr &= ~(1u << i);
    for (unsigned i = 0; i < 8; ++i)
        if (now - last_edge[i] >= FLASH_MS) recent &= ~(1u << i);
}

uint16_t tt2_dac(uint8_t lane) {
    // Nominal 0..10 V full scale. No per-module calibration in this demo.
    return (lanes[lane].held_mv * 4095u + 5000u) / 10000u;
}

uint8_t tt2_tr(void) { return tr; }

// One bounded form, no reader, heap, recursion or evaluation in an ISR.
// Only commit after the complete line has been validated.
static const char *submit(void) {
    const char *p = edit;
    if (strncmp(p, "(lane ", 6)) return "use (lane 1 500 ...)";
    p += 6;
    if (*p < '1' || *p > '4') return "lane must be 1-4";
    unsigned i = *p++ - '1';
    lane_t next = { .length = 0 };
    while (*p == ' ') {
        while (*p == ' ') ++p;
        if (next.length == STEPS) return "max 8 steps";
        if (!strncmp(p, "in", 2)) {
            next.steps[next.length++] = SAMPLE_IN;
            p += 2;
            continue;
        }
        if (!strncmp(p, "param", 5)) {
            next.steps[next.length++] = SAMPLE_PARAM;
            p += 5;
            continue;
        }
        if (*p < '0' || *p > '9') return "use mV, in or param";
        unsigned mv = 0;
        do {
            mv = mv * 10 + (*p++ - '0');
            if (mv > MAX_MV) return "range 0-5000 mV";
        } while (*p >= '0' && *p <= '9');
        next.steps[next.length++] = mv;
    }
    if (!next.length || *p != ')' || p[1]) return "use (lane 1 500 ...)";
    lanes[i] = next;
    tr &= ~(1u << i);
    used = 0;
    return "saved in RAM";
}

void tt2_key(uint8_t key, uint32_t now) {
    if (key == 27) {
        used = 0;
        tt2_edges(0xf0, now);
        message = "reset all";
    } else if (key == 127 && used) { // Delete cancels without resetting outputs
        used = 0;
        message = "edit cancelled";
    } else if (!used && key >= '1' && key <= '8') {
        tt2_edges(1u << (key - '1'), now);
    } else if (key == '\n' && used) {
        edit[used] = 0;
        message = submit();
    } else if (key == '\b' && used) {
        --used;
        message = used ? "editing" : "edit cancelled";
    } else if ((used || key == '(') && key >= ' ' && key <= '~') {
        if (used == sizeof edit - 1) {
            message = "line full";
            return;
        }
        edit[used++] = key;
        message = "enter to apply";
    }
}

uint8_t tt2_keys(uint8_t previous[6], const uint8_t report[8], uint8_t keys[6]) {
    uint8_t count = 0;
    for (unsigned i = 2; i < 8; ++i)
        if (report[i] && report[i] <= 3) return 0; // rollover/error

    for (unsigned i = 2; i < 8; ++i) {
        uint8_t code = report[i];
        if (!code || memchr(previous, code, 6)) continue;
        if (report[0] & ~0x22) continue; // allow either Shift
        if (code >= 4 && code <= 29) keys[count++] = 'a' + code - 4;
        else if (code >= 30 && code <= 39)
            keys[count++] = (report[0] ? "!@#$%^&*()" : "1234567890")[code - 30];
        else if (code == 40) keys[count++] = '\n';
        else if (code == 41) keys[count++] = 27;
        else if (code == 42) keys[count++] = '\b';
        else if (code == 44) keys[count++] = ' ';
        else if (code == 76) keys[count++] = 127;
        // Keep punctuation in the edit so e.g. 1.5 is rejected, never read as 15.
        else if (code >= 45 && code <= 56)
            keys[count++] = "-=[]\\#;'`,./"[code - 45];
    }
    memcpy(previous, report + 2, 6);
    return count;
}

static void four_digits(char *p, unsigned value) {
    for (unsigned i = 4; i; value /= 10) p[--i] = '0' + value % 10;
}

void tt2_line(uint8_t row, uint8_t keyboard, char *out) {
    if (row == 0) {
        strcpy(out, keyboard ? "tt2  ........   KBD" : "tt2  ........   ---");
        for (unsigned i = 0; i < 8; ++i)
            if (recent & (1u << i)) out[5 + i] = '1' + i;
    } else if (row == 1) {
        strcpy(out, "IN 0000   PARAM 0000");
        four_digits(out + 3, input);
        four_digits(out + 16, param);
    } else if (row < 6) {
        unsigned i = row - 2;
        const lane_t *lane = &lanes[i];
        strcpy(out, "CV1   -/0   0000mV  .");
        out[2] += i;
        if (lane->position) out[6] = '0' + lane->position;
        out[8] += lane->length;
        four_digits(out + 12, lane->held_mv);
        if (tr & (1u << i)) out[20] = '*';
    } else if (row == 6) {
        strcpy(out, message);
    } else if (used) {
        unsigned n = used < 20 ? used : 20;
        memcpy(out, edit + used - n, n);
        out[n] = '_';
        out[n + 1] = 0;
    } else {
        strcpy(out, "(lane 1 500 1500)");
    }
}
