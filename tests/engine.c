#include "engine.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *row(unsigned index) {
    static char line[22];
    tt2_line(index, 1, line);
    assert(strlen(line) <= 21);
    return line;
}

static void type_line(const char *s) {
    while (*s) tt2_key(*s++, 0);
    tt2_key('\n', 0);
}

static void test_gates(void) {
    tt2_init();
    assert(!tt2_tr());
    for (unsigned i = 0; i < 4; ++i) assert(!tt2_dac(i));
    tt2_adc(4095, 42);
    assert(!strcmp(row(1), "IN 4095   PARAM 0042"));
    tt2_edges(15, 100);
    assert(tt2_tr() == 15);
    const unsigned first[] = { 205, 819, 307, 1024 };
    const unsigned lengths[] = { 4, 3, 5, 2 };
    for (unsigned i = 0; i < 4; ++i) assert(tt2_dac(i) == first[i]);
    tt2_tick(109);
    assert(tt2_tr() == 15);
    tt2_edges(1, 109);
    tt2_tick(110);
    assert(tt2_tr() == 1 && tt2_dac(0) == 410);
    tt2_tick(119);
    assert(tt2_tr() == 0 && tt2_dac(0) == 410);

    for (unsigned i = 0; i < 4; ++i) {
        uint8_t clock = 1u << i;
        tt2_edges(clock << 4, 120);
        assert(!tt2_dac(i));
        for (unsigned n = 0; n <= lengths[i]; ++n) {
            tt2_edges(clock, 120);
            assert(row(2 + i)[6] == (char)('1' + n % lengths[i]));
        }
        assert(tt2_dac(i) == first[i]);
        tt2_edges(clock, 120);
        tt2_edges(clock | (clock << 4), 120);
        assert(tt2_dac(i) == first[i]);
    }
    assert(strstr(row(0), "12345678"));
    tt2_tick(220);
    assert(strstr(row(0), "........"));
    tt2_edges(8, UINT32_MAX - 4);
    tt2_tick(4);
    assert(tt2_tr() == 8);
    tt2_tick(5);
    assert(!tt2_tr());
}

static void test_editor(void) {
    tt2_init();
    tt2_key('1', 0);
    tt2_key('2', 0);
    type_line("(lane 1 5000 0 1500)");
    assert(!tt2_dac(0) && tt2_tr() == 2 && tt2_dac(1) == 819);
    tt2_key('1', 0);
    assert(tt2_dac(0) == 2048);
    tt2_key('1', 0);
    assert(tt2_dac(0) == 0 && tt2_tr() == 3);
    tt2_key('5', 0);
    assert(tt2_tr() == 2);
    tt2_key(27, 0);
    assert(!tt2_tr() && !tt2_dac(1));
    tt2_edges(1, 0);
    assert(tt2_dac(0) == 2048);

    const char *bad[] = { "(", "(lane 1)", "(lane 1 -12)", "(lane 5 60)",
        "(lane 1 5001)", "(lane 1 999999999999)", "(lane 1 1 2 3 4 5 6 7 8 9)",
        "(lane 1 333", "(lane 1 300)junk", "(lane 1 1.5)", "(lane 11 0)" };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        type_line(bad[i]);
        assert(strcmp(row(6), "saved in RAM"));
        assert(tt2_dac(0) == 2048 && tt2_tr() == 1);
        tt2_key(27, 0);
        tt2_edges(1, 0);
        assert(tt2_dac(0) == 2048);
    }
    type_line("(lane 1 1000 2000 3000 4000 5000 1000 2000 3000)");
    assert(!strcmp(row(6), "saved in RAM"));
    tt2_key('1', 1);
    assert(strstr(row(2), "1/8   1000mV"));
    type_line("(lane 4 1234x");
    tt2_key('\b', 1);
    type_line(")");
    tt2_key('4', 1);
    assert(strstr(row(5), "1/1   1234mV"));
    for (int i = 0; i < 100; ++i) tt2_key('(', 0);
    assert(!strcmp(row(6), "line full"));
    assert(strlen(row(7)) == 21);
    tt2_key(127, 1);
    assert(tt2_dac(0) == 410 && !strcmp(row(6), "edit cancelled"));
    type_line("(lane 1 param param param param param param param param)");
    assert(!strcmp(row(6), "saved in RAM"));
}

static void test_sample_hold(void) {
    tt2_init();
    type_line("(lane 3 param in 1000)");
    tt2_adc(0, 4095);
    tt2_edges(4, 0);
    assert(tt2_dac(2) == 2048);
    tt2_adc(2048, 0);
    tt2_tick(100);
    assert(tt2_dac(2) == 2048);
    tt2_edges(4, 100);
    assert(tt2_dac(2) == 1024);
    tt2_edges(4, 200);
    assert(tt2_dac(2) == 410);
    tt2_edges(4, 300);
    assert(tt2_dac(2) == 0 && tt2_tr() == 4);
}

static void test_hid(void) {
    uint8_t prev[6] = { 0 }, keys[6];
    uint8_t report[8] = { 0, 0, 30, 33 };
    assert(tt2_keys(prev, report, keys) == 2);
    assert(keys[0] == '1' && keys[1] == '4');
    assert(!tt2_keys(prev, report, keys));
    report[2] = 1; // rollover shouldn't forget held keys
    assert(!tt2_keys(prev, report, keys));
    report[2] = 30;
    assert(!tt2_keys(prev, report, keys));
    report[0] = 2;
    report[2] = 38;
    assert(tt2_keys(prev, report, keys) == 1 && keys[0] == '(');
    report[0] = 32;
    report[2] = 39;
    assert(tt2_keys(prev, report, keys) == 1 && keys[0] == ')');
    uint8_t letters[8] = { 0, 0, 15, 4, 17, 8, 44, 40 };
    assert(tt2_keys(prev, letters, keys) == 6 && !memcmp(keys, "lane \n", 6));
    memset(report, 0, sizeof report);
    assert(!tt2_keys(prev, report, keys));
    report[2] = 30;
    assert(tt2_keys(prev, report, keys) == 1 && keys[0] == '1');
}

int main(void) {
    test_gates();
    test_editor();
    test_sample_hold();
    test_hid();
    puts("PASS  gates, pulse timing, DAC codes, editor, display, HID");
}
