// tt2 on monome Teletype (AT32UC3B0512). Only main owns the shared SPI bus.
#include <string.h>

// ASF (Atmel Software Framework, vendored in libavr32)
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
#include "init_teletype.h"
#include "conf_usb_host.h"
#include "engine.h"

////////////////////////////////////////////////////////////////////////////////
// hardware bring-up

// The teletype bridges pin B00 to B01 on newer hardware revisions; screen.c
// calls get_revision() to pick the right OLED init sequence. We drive B00 low
// and read B01 (with pull-up): bridged -> reads low -> revision 1.
u8 get_revision(void) {
    return gpio_get_pin_value(B01) == 0;
}

static void tt2_init_gpio(void) {
    for (unsigned i = 0; i < 4; ++i)
        gpio_configure_pin(B08 + i, GPIO_DIR_OUTPUT | GPIO_INIT_LOW);
    for (unsigned i = 0; i < 8; ++i)
        gpio_configure_pin(A00 + i, GPIO_DIR_INPUT);
    gpio_configure_pin(NMI, GPIO_DIR_INPUT | GPIO_PULL_UP);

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

    static const spi_options_t dac = {
        .reg = DAC_SPI_NPCS, .baudrate = 2000000, .bits = 8,
        .stay_act = 1, .spi_mode = 1, .modfdis = 1
    };
    static const spi_options_t adc = {
        .reg = ADC_SPI_NPCS, .baudrate = 20000000, .bits = 16,
        .trans_delay = 5, .spi_mode = 2
    };
    static const spi_options_t oled = {
        .reg = OLED_SPI_NPCS, .baudrate = 20000000, .bits = 8,
        .stay_act = 1, .spi_mode = 3, .modfdis = 1
    };
    spi_initMaster(SPI, &dac);
    spi_selectionMode(SPI, 0, 0, 0);
    spi_enable(SPI);
    spi_setupChipReg(SPI, &dac, FPBA_HZ);
    spi_setupChipReg(SPI, &adc, FPBA_HZ);
    spi_setupChipReg(SPI, &oled, FPBA_HZ);
}

// Each daisy-chain transaction addresses the far DAC first (CV3/4).
static void dac_word(uint8_t command, uint16_t code) {
    spi_write(SPI, command);
    spi_write(SPI, code >> 4);
    spi_write(SPI, (uint8_t)(code << 4));
}

static void outputs(void) {
    static uint16_t previous[4] = { 0xffff, 0xffff, 0xffff, 0xffff };
    static uint8_t gates;
    for (unsigned i = 0; i < 2; ++i) {
        uint16_t near = tt2_dac(i), far = tt2_dac(i + 2);
        if (near == previous[i] && far == previous[i + 2]) continue;
        uint8_t command = i ? 0x38 : 0x31;
        spi_selectChip(SPI, DAC_SPI_NPCS);
        dac_word(command, far);
        dac_word(command, near);
        spi_unselectChip(SPI, DAC_SPI_NPCS);
        previous[i] = near;
        previous[i + 2] = far;
    }
    uint8_t next = tt2_tr();
    if (next != gates) {
        gpio_set_group_low(1, (gates & ~next) << 8);
        gpio_set_group_high(1, (next & ~gates) << 8);
        gates = next;
    }
}

// AD7923: each transfer reads the channel selected on the previous one.
// WRITE, normal power, reference range, straight binary, left-justified.
enum { ADC_IN = 0x8330, ADC_PARAM = 0x8730 };
static uint16_t adc_transfer(uint16_t command) {
    uint16_t value = 0;
    spi_selectChip(SPI, ADC_SPI_NPCS);
    spi_write(SPI, command);
    spi_read(SPI, &value);
    spi_unselectChip(SPI, ADC_SPI_NPCS);
    return value & 0xfff;
}

// Latch one rising edge per input between foreground passes. IRQ level 3
// stays enabled during the OLED driver's level 1/2 critical sections.
static volatile uint8_t pending;

__attribute__((__interrupt__))
static void trigger_irq(void) {
    for (unsigned i = 0; i < 8; ++i) {
        if (gpio_get_pin_interrupt_flag(A00 + i)) {
            gpio_clear_pin_interrupt_flag(A00 + i);
            pending |= 1u << i;
        }
    }
}

static uint8_t take_edges(void) {
    irqflags_t flags = cpu_irq_save();
    uint8_t edges = pending;
    pending = 0;
    cpu_irq_restore(flags);
    return edges;
}

// Reuse one 128 x 8 pixel buffer. Update at most one row per pass.
static void refresh(void) {
    static uint8_t row;
    static uint8_t pixels[128 * 8];
    static region line = { .w = 128, .h = 8, .data = pixels, .len = sizeof pixels };
    static char previous[8][22];
    char text[22];
    tt2_line(row, keyboard_connected(), text);
    if (strcmp(text, previous[row])) {
        strcpy(previous[row], text);
        line.y = row * 8;
        region_fill(&line, 0);
        font_string_region_clip(&line, text, 0, 0, 0xf, 0);
        region_draw(&line);
    }
    row = (row + 1) % 8;
}

int main(void) {
    sysclk_init();
    init_dbg_rs232(FMCK_HZ);
    tt2_init_gpio();
    tt2_init_spi();
    irq_initialize_vectors();
    cpu_irq_enable();

    tt2_init();
    spi_selectChip(SPI, DAC_SPI_NPCS);
    spi_write(SPI, 0x80); // enable daisy chaining
    spi_write(SPI, 0xff);
    spi_write(SPI, 0xff);
    spi_unselectChip(SPI, DAC_SPI_NPCS);
    outputs();
    adc_transfer(0xffff);
    delay_us(5);
    adc_transfer(ADC_IN);
    init_oled();
    uhc_start();

    cpu_irq_disable();
    INTC_register_interrupt(&trigger_irq, AVR32_GPIO_IRQ_0, AVR32_INTC_INT3);
    for (unsigned i = 0; i < 8; ++i) {
        gpio_enable_pin_interrupt(A00 + i, GPIO_RISING_EDGE);
        gpio_clear_pin_interrupt_flag(A00 + i);
    }
    cpu_irq_enable();

    uint32_t anchor = Get_system_register(AVR32_COUNT);
    uint32_t now = 0;
    uint8_t button = 0;
    while (1) {
        // COUNT is free running at 60 MHz. Subtract before scaling for wrap.
        uint32_t cycles = Get_system_register(AVR32_COUNT) - anchor;
        bool tick = cycles >= FCPU_HZ / 1000;
        if (tick) {
            uint32_t elapsed = cycles / (FCPU_HZ / 1000);
            anchor += elapsed * (FCPU_HZ / 1000);
            now += elapsed;
            tt2_tick(now);
            if (gpio_get_pin_value(NMI)) button = 0;
            else if (button < 20 && ++button == 20) tt2_key(27, now);
        }
        uint8_t edges = take_edges();
        uint8_t key = keyboard_read();
        // Sample once for the entire clock batch, plus idle OLED monitoring.
        if ((edges & 15) || (key >= '1' && key <= '4') || (tick && now % 32 == 0)) {
            adc_transfer(ADC_IN);
            uint16_t input = adc_transfer(ADC_PARAM);
            tt2_adc(input, adc_transfer(ADC_IN));
        }
        if (edges) tt2_edges(edges, now);
        if (key) tt2_key(key, now);
        if (edges || key || tick) outputs();
        if (tick && now % 4 == 0) refresh();
    }
}
