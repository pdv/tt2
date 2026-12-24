#define _POSIX_C_SOURCE 200809L
#include "engine.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t now;

static void display(void) {
    for (unsigned row = 0; row < 8; ++row) {
        char line[22];
        tt2_line(row, 1, line);
        printf("| %-21s |\n", line);
    }
    printf("%" PRIu32 " ms   TR 4321 = ", now);
    uint8_t gates = tt2_tr();
    for (unsigned bit = 8; bit; bit >>= 1) putchar(gates & bit ? '1' : '0');
    printf("   DAC [%u, %u, %u, %u]\n\n",
           tt2_dac(0), tt2_dac(1), tt2_dac(2), tt2_dac(3));
    fflush(stdout);
}

static bool number(const char *s, uint32_t limit, uint32_t *out) {
    if (!s || (*s != '+' && !isdigit((unsigned char)*s))) return false;
    char *end;
    errno = 0;
    unsigned long value = strtoul(s, &end, 10);
    if (errno || end == s || *end || value > limit) return false;
    *out = (uint32_t)value;
    return true;
}

static const char usage[] =
    "use gates 1-8, +ms, reset, adc, a (lane ...) form up to 56 bytes, or quit";
static const char whitespace[] = " \t\r\n\v\f";

static const char *command(char *line) {
    if (*line == '(') {
        if (strlen(line) > 56) return usage;
        for (const char *p = line; *p; ++p)
            if (*p < ' ' || *p > '~') return usage;
        tt2_key(127, now); // Cancel any previous failed edit.
        while (*line) tt2_key(*line++, now);
        tt2_key('\n', now);
    } else if (*line == '+') {
        uint32_t ms;
        if (!number(line + 1, UINT32_MAX, &ms)) return "use +milliseconds";
        now += ms;
        tt2_tick(now);
    } else if (!strcmp(line, "reset")) {
        tt2_key(27, now);
    } else if (!strncmp(line, "adc ", 4)) {
        uint32_t input, param;
        if (!number(strtok(line + 4, whitespace), 4095, &input) ||
            !number(strtok(NULL, whitespace), 4095, &param) ||
            strtok(NULL, whitespace))
            return "use adc IN PARAM with two values from 0 to 4095";
        tt2_adc(input, param);
    } else {
        uint8_t mask = 0;
        for (; *line; ++line) {
            if (*line < '1' || *line > '8') return usage;
            mask |= 1u << (*line - '1');
        }
        tt2_edges(mask, now);
    }
    return NULL;
}

int main(void) {
    tt2_init();
    puts("tt2 | 1234 fires gates together, 5-8 reset lanes, +10 advances 10 ms");
    puts("Try (lane 1 500 param in), adc 1024 2048, reset, quit");
    display();

    char *buffer = NULL;
    size_t capacity = 0;
    ssize_t length;
    while ((length = getline(&buffer, &capacity, stdin)) >= 0) {
        if (memchr(buffer, '\0', length)) {
            fprintf(stderr, "%s\n", usage);
            continue;
        }
        while (length && isspace((unsigned char)buffer[length - 1])) --length;
        buffer[length] = '\0';
        char *line = buffer + strspn(buffer, whitespace);
        if (!strcmp(line, "quit")) break;
        const char *error = command(line);
        if (error) fprintf(stderr, "%s\n", error);
        else display();
    }
    free(buffer);
    return ferror(stdin) || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
