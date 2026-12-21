#ifndef N64_EXPANSION_H
#define N64_EXPANSION_H
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    N64_INVALID = 0,
    N64_GLN64_4,
    N64_GLN64_8,
    N64_RICE_4,
    N64_RICE_8
} n64_variant;

// Classify by cartridge ID (including ZIPs), not filename.
n64_variant n64_select_variant(FILE *rom, bool zip);
n64_variant n64_with_renderer(n64_variant variant, bool rice);
const char *n64_emulator_path(n64_variant variant);
#endif
