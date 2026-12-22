/* Arcade catalogue: short ROM IDs and titles, lazily read from SD. */
#ifndef SWISS_ARCADE_CATALOG_H
#define SWISS_ARCADE_CATALOG_H
#include <stdbool.h>
typedef enum {
    ARCADE_UNSUPPORTED, ARCADE_FBA, ARCADE_NEOGEO, ARCADE_CPS1, ARCADE_CPS2
} arcade_core_t;
typedef struct {
    const char *name;
    const char *title;
    arcade_core_t core;
} arcade_entry_t;
bool arcadeCatalogLoad(void);
const arcade_entry_t *arcadeLookup(const char *path);
const char *arcadeCoreFile(arcade_core_t core);
const char *arcadeCoreLabel(arcade_core_t core);
#endif
