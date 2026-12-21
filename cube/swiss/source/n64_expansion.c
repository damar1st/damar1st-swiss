#include "n64_expansion.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

static uint16_t le16(const unsigned char *p) {
    return (uint16_t)(p[0] | p[1] << 8);
}
static uint32_t le32(const unsigned char *p) {
    return (uint32_t)le16(p) | (uint32_t)le16(p + 2) << 16;
}
static bool read_at(FILE *f, uint32_t off, void *p, size_t n) {
    return off <= 0x7fffffffu && !fseek(f, (long)off, SEEK_SET) && fread(p, 1, n, f) == n;
}

// Read only the first 64 uncompressed bytes of a single-ROM ZIP.
// Full extraction and CRC validation remain in Cube64.
static bool zip_header(FILE *f, unsigned char header[64]) {
    if (fseek(f, 0, SEEK_END)) return false;
    long len = ftell(f);
    if (len < 22 || (unsigned long)len > 0x7ffffffful) return false;
    uint32_t size = (uint32_t)len, tail_size = size < 65557u ? size : 65557u;
    unsigned char *tail = malloc(tail_size);
    if (!tail) return false;
    if (!read_at(f, size - tail_size, tail, tail_size)) {
        free(tail);
        return false;
    }
    int eocd = (int)tail_size - 22;
    while (eocd >= 0 && (le32(tail + eocd) != 0x06054b50u ||
           (uint32_t)eocd + 22u + le16(tail + eocd + 20) != tail_size)) --eocd;
    if (eocd < 0) { free(tail); return false; }
    const unsigned char *end = tail + eocd;
    uint32_t end_off = size - tail_size + (uint32_t)eocd;
    uint32_t central = le32(end + 16), central_size = le32(end + 12);
    uint16_t count = le16(end + 10);
    bool valid = !le16(end + 4) && !le16(end + 6) &&
        le16(end + 8) == count && count && count != 0xffffu &&
        central <= end_off && central_size == end_off - central;
    free(tail);
    if (!valid) return false;

    uint32_t pos = central, local = 0, compressed = 0, unpacked = 0;
    uint16_t flags = 0, method = 0;
    unsigned found = 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned char h[46];
        if (pos > end_off || end_off - pos < sizeof(h) ||
            !read_at(f, pos, h, sizeof(h)) || le32(h) != 0x02014b50u) return false;
        uint16_t name = le16(h+28);
        uint32_t span = (uint32_t)sizeof(h) + name + le16(h+30) + le16(h+32);
        if (span > end_off - pos || le16(h+34)) return false;
        char ext[4];
        if (name >= 4) {
            if (!read_at(f, pos + sizeof(h) + name - 4, ext, 4)) return false;
            if (!strncasecmp(ext, ".z64", 4) || !strncasecmp(ext, ".v64", 4) ||
                !strncasecmp(ext, ".n64", 4)) {
                if (++found != 1) return false;
                flags = le16(h+8); method = le16(h+10);
                compressed = le32(h+20); unpacked = le32(h+24); local = le32(h+42);
            }
        }
        pos += span;
    }
    if (pos != end_off || found != 1 || (flags & ~0x080eu) ||
        (method != 0 && method != 8) || unpacked < 64 ||
        unpacked > 64u*1024u*1024u || (unpacked & 3) || !compressed ||
        (method == 0 && compressed != unpacked)) return false;
    unsigned char lh[30];
    if (local > central || central - local < sizeof(lh) ||
        !read_at(f, local, lh, sizeof(lh)) || le32(lh) != 0x04034b50u ||
        le16(lh+6) != flags || le16(lh+8) != method) return false;
    uint32_t span = (uint32_t)sizeof(lh) + le16(lh+26) + le16(lh+28);
    if (span > central - local) return false;
    uint32_t data = local + span;
    if (compressed > central - data) return false;
    if (method == 0) return read_at(f, data, header, 64);

    z_stream z = {0};
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
    unsigned char input[1024];
    z.next_out = header;
    z.avail_out = 64;
    while (z.avail_out) {
        if (!z.avail_in) {
            unsigned n = compressed < sizeof(input) ? compressed : sizeof(input);
            if (!n || !read_at(f, data, input, n)) break;
            data += n; compressed -= n;
            z.next_in = input; z.avail_in = n;
        }
        int result = inflate(&z, Z_NO_FLUSH);
        if (result != Z_OK) break;
    }
    valid = z.avail_out == 0;
    inflateEnd(&z);
    return valid;
}

n64_variant n64_select_variant(FILE *rom, bool zip) {
    unsigned char h[64];
    if (!rom || !(zip ? zip_header(rom, h) : read_at(rom, 0, h, sizeof(h)))) return 0;
    unsigned swap;
    if (!memcmp(h, "\x80\x37\x12\x40", 4)) swap = 0;       // z64
    else if (!memcmp(h, "\x37\x80\x40\x12", 4)) swap = 1;  // v64
    else if (!memcmp(h, "\x40\x12\x37\x80", 4)) swap = 3;  // n64
    else return 0;
    // Cartridge ID bytes, independent of name, region and ROM byte order.
    unsigned char a = h[0x3c ^ swap], b = h[0x3d ^ swap];
    unsigned id = ((unsigned)a << 8) | b;
    // Keep the existing Expansion Pak allowlist. Graphics selection is independent.
    bool expansion = id == 0x444f || // DO: Donkey Kong 64
                     id == 0x5a53 || // ZS: Majora's Mask
                     id == 0x5044 || // PD: Perfect Dark
                     id == 0x5351;   // SQ: StarCraft 64
    // Cube64 1.4.2 documents Rice as faster on some games. Prefer it in Auto.
    // glN64 supports framebuffer textures (notably the Ocarina of Time pause menu).
    // Hardware compatibility and performance remain game-dependent.
    bool rice = id != 0x5a4c; // ZL: The Legend of Zelda: Ocarina of Time
    return rice ? (expansion ? N64_RICE_8 : N64_RICE_4) :
                  (expansion ? N64_GLN64_8 : N64_GLN64_4);
}

// A manual renderer choice never changes the automatic Expansion Pak decision.
n64_variant n64_with_renderer(n64_variant variant, bool rice) {
    if (variant == N64_INVALID) return N64_INVALID;
    bool expansion = variant == N64_GLN64_8 || variant == N64_RICE_8;
    return rice ? (expansion ? N64_RICE_8 : N64_RICE_4) :
                  (expansion ? N64_GLN64_8 : N64_GLN64_4);
}

const char *n64_emulator_path(n64_variant variant) {
    switch (variant) {
        case N64_GLN64_4: return "emulators/cube64/cube64-glN64.dol";
        case N64_GLN64_8: return "emulators/cube64/cube64-glN64-exp.dol";
        case N64_RICE_4:  return "emulators/cube64/cube64-Rice.dol";
        case N64_RICE_8:  return "emulators/cube64/cube64-Rice-exp.dol";
        default: return NULL;
    }
}
