// tt2 - a minimal "hello world" for the monome teletype (Atmel UC3B0512).
//
// This is a deliberately stripped-down starting point. It brings up just
// enough hardware to draw text on the OLED:
//
//   1. system clocks (sysclk)
//   2. the debug UART (so screen.c's print_dbg() calls have somewhere to go)
//   3. GPIO + SPI for the OLED
//   4. the OLED controller itself (init_oled)
//
// then it draws a couple of lines of text and idles forever.
//
// None of the teletype application (the scripting language, ops, grid, USB
// host, i2c, ADC, timers, ...) is included. Add what you need from libavr32
// and wire up new source files in ../module/config.mk.

#include <string.h>

// ASF (Atmel Software Framework, via the libavr32 submodule)
#include "board.h"        // pulls in conf_board.h (pin + peripheral defines)
#include "delay.h"
#include "gpio.h"
#include "intc.h"
#include "interrupt.h"
#include "print_funcs.h"
#include "spi.h"
#include "sysclk.h"

// libavr32
#include "font.h"
#include "region.h"
#include "screen.h"
#include "types.h"

////////////////////////////////////////////////////////////////////////////////
// hardware bring-up

// The teletype bridges pin B00 to B01 on newer hardware revisions; screen.c
// calls get_revision() to pick the right OLED init sequence. We drive B00 low
// and read B01 (with pull-up): bridged -> reads low -> revision 1.
u8 get_revision(void) {
    return gpio_get_pin_value(B01) == 0;
}

static void tt2_init_gpio(void) {
    // OLED control pins
    gpio_enable_gpio_pin(OLED_DC_PIN);
    gpio_enable_gpio_pin(OLED_RES_PIN);
    gpio_configure_pin(OLED_DC_PIN, GPIO_DIR_OUTPUT);
    gpio_configure_pin(OLED_RES_PIN, GPIO_DIR_OUTPUT);

    // revision-detection bridge (see get_revision above)
    gpio_enable_gpio_pin(B00);
    gpio_enable_gpio_pin(B01);
    gpio_enable_pin_pull_up(B01);
    gpio_configure_pin(B00, GPIO_DIR_OUTPUT);
    gpio_set_pin_low(B00);
}

static void tt2_init_spi(void) {
    sysclk_enable_pba_module(SYSCLK_SPI);

    // route the SPI signals to their pins
    static const gpio_map_t SPI_GPIO_MAP = {
        { SPI_SCK_PIN, SPI_SCK_FUNCTION },
        { SPI_MISO_PIN, SPI_MISO_FUNCTION },
        { SPI_MOSI_PIN, SPI_MOSI_FUNCTION },
        { SPI_NPCS0_PIN, SPI_NPCS0_FUNCTION },
        { SPI_NPCS1_PIN, SPI_NPCS1_FUNCTION },
        { SPI_NPCS2_PIN, SPI_NPCS2_FUNCTION },
    };
    gpio_enable_module(SPI_GPIO_MAP,
                       sizeof(SPI_GPIO_MAP) / sizeof(SPI_GPIO_MAP[0]));

    spi_options_t spiOptions = { .reg = OLED_SPI_NPCS,
                                 .baudrate = 20000000,
                                 .bits = 8,
                                 .trans_delay = 0,
                                 .spck_delay = 0,
                                 .stay_act = 1,
                                 .spi_mode = 3,
                                 .modfdis = 1 };

    spi_initMaster(SPI, &spiOptions);
    spi_selectionMode(SPI, 0, 0, 0);
    spi_enable(SPI);

    // configure the chip-select register the OLED lives on
    spi_setupChipReg(SPI, &spiOptions, sysclk_get_pba_hz());
}

////////////////////////////////////////////////////////////////////////////////
// screen

// one 128x8 region per line of text (matches teletype's font metrics)
static region line[4] = { { .w = 128, .h = 8, .x = 0, .y = 20 },
                          { .w = 128, .h = 8, .x = 0, .y = 30 },
                          { .w = 128, .h = 8, .x = 0, .y = 40 },
                          { .w = 128, .h = 8, .x = 0, .y = 50 } };

// draw a string into one line region (fg 0x0-0xf brightness) and push it out
static void draw_line(u8 i, const char* str) {
    region_fill(&line[i], 0);                        // clear (also marks dirty)
    font_string_region_clip(&line[i], str, 0, 0, 0xf, 0);
    region_draw(&line[i]);
}

static region screen = {
    .w =  128,
    .h = 48,
    .x = 0,
    .y = 0,
};

static void draw_screen(void) {
    region_fill(&screen, 1);
}

////////////////////////////////////////////////////////////////////////////////
// main

int main(void) {
    sysclk_init();
    init_dbg_rs232(FMCK_HZ);

    tt2_init_gpio();
    tt2_init_spi();

    // set up the exception/interrupt table. We don't register any handlers,
    // but screen.c briefly toggles the global interrupt enable, so the vectors
    // need to be valid.
    irq_initialize_vectors();
    cpu_irq_enable();

    init_oled();

    // allocate the per-line pixel buffers
    for (u8 i = 0; i < 4; i++) region_alloc(&line[i]);

    // draw_line(0, "HELLO WORLD");
    draw_line(1, "biz bas");
    // draw_screen();

    print_dbg("\r\n\r\n// tt2 hello world //\r\n");

    while (1) {
        // nothing to do - the screen holds its contents
    }
}
