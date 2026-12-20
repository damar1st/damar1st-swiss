#ifndef SWISS_ZIP_H
#define SWISS_ZIP_H

// Single-ROM ZIP reader for Cube64. Stream to a caller-owned SD cache file;
// no archive-controlled output paths and no full-ROM allocation.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

namespace SwissZip {
static const uint32_t MaxRom = 64u * 1024u * 1024u;
static const unsigned Chunk = 16384;
static uint16_t le16(const unsigned char *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t le32(const unsigned char *p) {
    return (uint32_t)le16(p) | ((uint32_t)le16(p + 2) << 16);
}
static bool readAt(FILE *f, uint32_t offset, void *p, size_t n) {
    return fseek(f, (long)offset, SEEK_SET) == 0 && fread(p, 1, n, f) == n;
}
static bool romName(const char *s, size_t n) {
    if (n < 4 || memchr(s, 0, n)) return false;
    s += n - 4;
    return !strncasecmp(s, ".z64", 4) || !strncasecmp(s, ".n64", 4) ||
           !strncasecmp(s, ".v64", 4);
}
struct Entry {
    uint32_t crc, compressed, size, offset;
    uint16_t method, flags;
};

static const char *findRom(FILE *f, Entry &entry, uint32_t &dataOffset) {
    if (fseek(f, 0, SEEK_END)) return "Cannot read ZIP";
    long length = ftell(f);
    if (length < 22 || (unsigned long)length > 0x7ffffffful) return "Invalid ZIP size";
    uint32_t fileSize = (uint32_t)length;
    unsigned tailSize = fileSize < 65557u ? fileSize : 65557u;
    unsigned char *tail = (unsigned char*)malloc(tailSize);
    if (!tail) return "Not enough memory for ZIP";
    if (!readAt(f, fileSize - tailSize, tail, tailSize)) {
        free(tail);
        return "Cannot read ZIP directory";
    }
    int eocd = (int)tailSize - 22;
    for (; eocd >= 0; --eocd) {
        if (le32(tail + eocd) == 0x06054b50u &&
            (unsigned)eocd + 22u + le16(tail + eocd + 20) == tailSize) break;
    }
    if (eocd < 0) { free(tail); return "Invalid ZIP directory"; }
    const unsigned char *end = tail + eocd;
    uint16_t count = le16(end + 10);
    uint32_t centralSize = le32(end + 12), central = le32(end + 16);
    uint32_t endOffset = fileSize - tailSize + (uint32_t)eocd;
    bool valid = !le16(end + 4) && !le16(end + 6) &&
                 le16(end + 8) == count && count && count != 0xffffu &&
                 central <= endOffset && centralSize == endOffset - central;
    free(tail);
    if (!valid) return "Split or ZIP64 archives unsupported";

    uint32_t pos = central;
    unsigned found = 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned char h[46];
        if (pos > endOffset || endOffset - pos < sizeof(h) ||
            !readAt(f, pos, h, sizeof(h)) || le32(h) != 0x02014b50u)
            return "Invalid ZIP entry";
        uint16_t nameLen = le16(h+28), extraLen = le16(h+30), commentLen = le16(h+32);
        uint32_t span = (uint32_t)sizeof(h) + nameLen + extraLen + commentLen;
        if (span > endOffset - pos || le16(h+34)) return "Invalid ZIP entry size";
        char suffix[4];
        if (nameLen >= 4 && !readAt(f, pos + sizeof(h) + nameLen - 4, suffix, 4))
            return "Cannot read ZIP name";
        // Only the suffix is needed: the ZIP name is never used as a path.
        if (nameLen >= 4 && romName(suffix, 4)) {
            if (++found != 1) return "ZIP must contain exactly one N64 ROM";
            entry.flags = le16(h+8);
            entry.method = le16(h+10);
            entry.crc = le32(h+16);
            entry.compressed = le32(h+20);
            entry.size = le32(h+24);
            entry.offset = le32(h+42);
        }
        pos += span;
    }
    if (pos != endOffset) return "Invalid ZIP directory size";
    if (!found) return "No N64 ROM in ZIP";
    if ((entry.flags & ~0x080eu) || (entry.method != 0 && entry.method != 8))
        return "Encrypted or unsupported ZIP compression";
    if (entry.size < 64 || entry.size > MaxRom || (entry.size & 3) ||
        !entry.compressed || (entry.method == 0 && entry.compressed != entry.size))
        return "Invalid N64 ROM size in ZIP";
    unsigned char local[30];
    if (entry.offset > central || central - entry.offset < sizeof(local) ||
        !readAt(f, entry.offset, local, sizeof(local)) || le32(local) != 0x04034b50u ||
        le16(local+6) != entry.flags || le16(local+8) != entry.method)
        return "Invalid ZIP local header";
    uint32_t localSpan = (uint32_t)sizeof(local) + le16(local+26) + le16(local+28);
    if (localSpan > central - entry.offset) return "Invalid ZIP data offset";
    dataOffset = entry.offset + localSpan;
    if (entry.compressed > central - dataOffset) return "Invalid ZIP data size";
    return NULL;
}

static const char *extract(FILE *in, FILE *out, const Entry &entry,
                           void (*progress)(float)) {
    const char *error = NULL;
    unsigned char *buffer = (unsigned char*)malloc(2 * Chunk);
    if (!buffer) return "Not enough memory to extract ZIP";
    unsigned char *output = buffer + Chunk;
    z_stream z;
    memset(&z, 0, sizeof(z));
    bool deflate = entry.method == 8;
    if (deflate && inflateInit2(&z, -MAX_WBITS) != Z_OK) {
        free(buffer);
        return "Cannot initialize ZIP decoder";
    }
    uint32_t left = entry.compressed, written = 0;
    uLong crc = crc32(0L, Z_NULL, 0);
    int status = Z_OK;
    unsigned char magic[4] = {0,0,0,0};
    uint32_t nextProgress = 0;
    while (!error) {
        if (z.avail_in == 0 && left) {
            unsigned n = left < Chunk ? left : Chunk;
            if (fread(buffer, 1, n, in) != n) { error = "ZIP read failed"; break; }
            left -= n;
            z.next_in = buffer;
            z.avail_in = n;
        }
        unsigned produced;
        if (deflate) {
            unsigned before = z.avail_in;
            z.next_out = output;
            z.avail_out = Chunk;
            status = inflate(&z, Z_NO_FLUSH);
            produced = Chunk - z.avail_out;
            if ((status != Z_OK && status != Z_STREAM_END) ||
                (!produced && before == z.avail_in && status != Z_STREAM_END)) {
                error = "Invalid compressed ROM"; break;
            }
        } else {
            produced = z.avail_in;
            memcpy(output, buffer, produced);
            z.avail_in = 0;
            if (!left) status = Z_STREAM_END;
        }
        if (produced > entry.size - written) { error = "ZIP ROM exceeds declared size"; break; }
        if (written < 4) {
            unsigned n = produced < 4 - written ? produced : 4 - written;
            memcpy(magic + written, output, n);
        }
        if (produced && fwrite(output, 1, produced, out) != produced) {
            error = "SD full or ZIP cache write failed"; break;
        }
        crc = crc32(crc, output, produced);
        written += produced;
        if (progress && written >= nextProgress) {
            progress((float)written / entry.size);
            nextProgress = written + 1024u * 1024u;
        }
        if (status == Z_STREAM_END) break;
    }
    if (!error && (left || z.avail_in || written != entry.size || crc != entry.crc))
        error = "ZIP ROM size or CRC mismatch";
    const uint32_t signature = le32(magic);
    if (!error && signature != 0x40123780u && signature != 0x12408037u &&
        signature != 0x80371240u)
        error = "Invalid N64 ROM header";
    if (deflate) inflateEnd(&z);
    free(buffer);
    return error;
}

// output must be a dedicated application cache path, not an existing ROM.
static const char *unpack(const char *input, const char *output, void (*progress)(float)) {
    FILE *in = fopen(input, "rb");
    if (!in) return "ZIP file not found";
    Entry entry = {};
    uint32_t dataOffset = 0;
    const char *error = findRom(in, entry, dataOffset);
    if (!error && fseek(in, (long)dataOffset, SEEK_SET)) error = "Cannot seek ZIP data";
    if (!error) {
        FILE *out = fopen(output, "wb");
        if (!out) error = "Cannot create ZIP cache on SD";
        else {
            error = extract(in, out, entry, progress);
            if (fclose(out) && !error) error = "Cannot flush ZIP cache";
            if (error) remove(output);
        }
    }
    fclose(in);
    return error;
}
} // namespace SwissZip
#endif
