// Only for clangd. These instructions are built into avr32-gcc.
unsigned int __builtin_mfsr(int);
void __builtin_mtsr(int, unsigned int);
void __builtin_ssrf(int);
void __builtin_csrf(int);
#define __builtin_bswap_16 __builtin_bswap16
