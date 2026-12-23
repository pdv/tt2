#pragma once

#include <stdint.h>

// Single instrument, called only from the foreground. Times are wrapping ms.
// Public functions also form the host simulator's C ABI.
void tt2_init(void);
void tt2_adc(uint16_t input, uint16_t param); // both 0..4095
void tt2_edges(uint8_t rising, uint32_t now);
void tt2_key(uint8_t key, uint32_t now);
void tt2_tick(uint32_t now);
uint16_t tt2_dac(uint8_t lane); // zero-based, 12-bit code
uint8_t tt2_tr(void);           // low four bits

// Render one of eight OLED rows into 22 bytes including the terminator.
void tt2_line(uint8_t row, uint8_t keyboard, char *out);

// Translate newly pressed US boot keyboard keys. Returns count, at most six.
uint8_t tt2_keys(uint8_t previous[6], const uint8_t report[8], uint8_t keys[6]);
