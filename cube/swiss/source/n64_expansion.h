#ifndef N64_EXPANSION_H
#define N64_EXPANSION_H
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

// Returns 4 or 8 for a recognized N64 header, 0 on invalid input.
int n64_memory_size(FILE *rom, bool zip);
#endif
