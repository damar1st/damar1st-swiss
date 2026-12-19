/* filemeta.h
	- file meta gathering
	by emu_kidid
 */

#ifndef FILEMETA_H
#define FILEMETA_H

#include <stdint.h>
#include <stdio.h>
#include "deviceHandler.h"

void populate_meta(file_handle *f);
bool copyGameCubeDisplayTitle(file_handle *f, char *title, size_t capacity);
void repopulate_meta(file_handle *f);
file_handle* meta_find_disc2(file_handle *f);
int meta_find_barrel_game(int curSelection);
void meta_thread_start(void *loadingBox);
void meta_thread_stop();
void meta_free(file_meta* meta);
#endif

