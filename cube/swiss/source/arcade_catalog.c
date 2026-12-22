/* Arcade catalogue loaded lazily from the SD card, not linked into Swiss. */
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <malloc.h>
#include "swiss.h"
#include "main.h"
#include "files.h"
#include "arcade_catalog.h"

#define ARCADE_DB_PATH "emulators/retroarch/arcade.tsv"
#define ARCADE_DB_HEADER "SWISSARCADE1\n"
#define ARCADE_DB_LIMIT (512 * 1024)
#define ARCADE_ENTRY_LIMIT 8192

static arcade_entry_t *arcade_games;
static size_t arcade_count;

/* Entry strings refer into the loaded buffer, kept for the life of Swiss.
 * Load on the main thread only; lookup is then read-only for the meta thread. */
static bool arcadeParse(char *data, size_t size)
{
    size_t header_len = sizeof(ARCADE_DB_HEADER) - 1;
    if (size <= header_len || memcmp(data, ARCADE_DB_HEADER, header_len) ||
        memchr(data, '\0', size))
        return false;
    size_t count = 0;
    for (size_t i = header_len; i < size; ++i)
        if (data[i] == '\n') ++count;
    if (!count || count > ARCADE_ENTRY_LIMIT || data[size - 1] != '\n')
        return false;

    arcade_entry_t *games = calloc(count, sizeof(*games));
    if (!games) return false;
    char *p = data + header_len;
    for (size_t i = 0; i < count; ++i) {
        char *end = strchr(p, '\n');
        if (!end) goto invalid;
        *end = '\0';
        if (end > p && end[-1] == '\r') end[-1] = '\0';
        char *type = strchr(p, '\t');
        if (!type) goto invalid;
        *type++ = '\0';
        char *title = strchr(type, '\t');
        if (!title) goto invalid;
        *title++ = '\0';
        if (!*p || strlen(p) >= 64 || !*title || strchr(title, '\t') ||
            type[0] < '0' || type[0] > '4' || type[1] ||
            (i && strcasecmp(games[i - 1].name, p) >= 0))
            goto invalid;
        games[i].name = p;
        games[i].core = (arcade_core_t)(type[0] - '0');
        games[i].title = title;
        p = end + 1;
    }
    arcade_count = count;
    arcade_games = games;
    return true;

invalid:
    free(games);
    return false;
}

bool arcadeCatalogLoad(void)
{
    if (arcade_games) return true;
    DEVICEHANDLER_INTERFACE *device = devices[DEVICE_CUR];
    if (!device || !device->initial || !device->statFile || !device->readFile || !device->closeFile)
        return false;
    file_handle file = {0};
    file.device = device;
    if (concat_path(file.name, device->initial->name, ARCADE_DB_PATH) >= sizeof(file.name))
        return false;
    if (device->statFile(&file) != 0 || file.fileType != IS_FILE ||
        !file.size || file.size > ARCADE_DB_LIMIT) {
        device->closeFile(&file);
        return false;
    }
    size_t size = file.size;
    char *data = memalign(32, size + 1);
    if (!data) {
        device->closeFile(&file);
        return false;
    }
    s32 got = device->readFile(&file, data, size);
    device->closeFile(&file);
    if (got != (s32)size) {
        free(data);
        return false;
    }
    data[size] = '\0';
    if (!arcadeParse(data, size)) {
        free(data);
        return false;
    }
    print_debug("Arcade catalogue loaded: %lu entries\n", (unsigned long)arcade_count);
    return true;
}

const arcade_entry_t *arcadeLookup(const char *path)
{
    if (!path) return NULL;
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    size_t len = strlen(name);
    if (len <= 4 || strcasecmp(name + len - 4, ".zip")) return NULL;
    char key[64];
    len -= 4;
    if (len >= sizeof(key)) return NULL;
    memcpy(key, name, len);
    key[len] = '\0';
    size_t lo = 0, hi = arcade_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int cmp = strcasecmp(key, arcade_games[mid].name);
        if (!cmp) return &arcade_games[mid];
        if (cmp < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

const char *arcadeCoreFile(arcade_core_t core)
{
    switch (core) {
        case ARCADE_FBA: return "fbalpha2012_libretro_ngc.dol";
        case ARCADE_NEOGEO: return "fbalpha2012_neogeo_libretro_ngc.dol";
        case ARCADE_CPS1: return "fbalpha2012_cps1_libretro_ngc.dol";
        case ARCADE_CPS2: return "fbalpha2012_cps2_libretro_ngc.dol";
        default: return NULL;
    }
}
const char *arcadeCoreLabel(arcade_core_t core)
{
    switch (core) {
        case ARCADE_FBA: return "ARCADE";
        case ARCADE_NEOGEO: return "NEOGEO";
        case ARCADE_CPS1: return "CPS1";
        case ARCADE_CPS2: return "CPS2";
        default: return "ARCADE?";
    }
}
