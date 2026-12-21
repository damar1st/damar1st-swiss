#ifndef UTIL_H
#define UTIL_H
#include <gccore.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include "deviceHandler.h"

#define RECENT_ERR_ENT_MISSING 1
#define RECENT_ERR_DEV_MISSING 2

char *endsWith(char *str, char *end);
bool isGameBoyROM(char *filename);
int getGameBoyLibraryKind(char *path);
bool isSegaROM(char *filename);
bool isNintendoROM(char *filename);
bool isN64ROM(char *filename);
bool isPS1Disc(char *filename);
bool isAtariROM(char *filename);
bool isNeoGeoROM(char *filename);
bool isPCEROM(char *filename);
bool canLoadFileType(char *filename, char **extraExtensions);
bool checkExtension(char *filename, char **extraExtensions);
char *getRelativeName(char *path);
char *getRelativePath(char *path, char *parentPath);
bool getParentPath(char *path, char *parentPath);
char *getDevicePath(char *path);
typedef enum {
	GAME_SYSTEM_PATH_NONE,
	GAME_SYSTEM_PATH_GC,
	GAME_SYSTEM_PATH_GB,
	GAME_SYSTEM_PATH_MD,
	GAME_SYSTEM_PATH_SMS,
	GAME_SYSTEM_PATH_GG,
	GAME_SYSTEM_PATH_NES,
	GAME_SYSTEM_PATH_SNES,
	GAME_SYSTEM_PATH_N64,
	GAME_SYSTEM_PATH_A2600,
	GAME_SYSTEM_PATH_PS1,
	GAME_SYSTEM_PATH_NEOGEO,
	GAME_SYSTEM_PATH_PCE
} game_system_path_t;
game_system_path_t getGameSystemPath(char *path);
bool isGameSystemPath(char *path);
const char *stripLibraryNumber(const char *label);
typedef enum {
	CONSOLE_FOLDER_GC,
	CONSOLE_FOLDER_GB,
	CONSOLE_FOLDER_GBC,
	CONSOLE_FOLDER_GBA,
	CONSOLE_FOLDER_MD,
	CONSOLE_FOLDER_SMS,
	CONSOLE_FOLDER_GG,
	CONSOLE_FOLDER_NES,
	CONSOLE_FOLDER_SNES,
	CONSOLE_FOLDER_N64,
	CONSOLE_FOLDER_A2600,
	CONSOLE_FOLDER_PS1,
	CONSOLE_FOLDER_NEOGEO,
	CONSOLE_FOLDER_PCE,
	CONSOLE_FOLDER_COUNT
} console_folder_icon_t;
int getConsoleFolderKind(char *path);
const char *getConsoleFolderName(char *path);
char *getExternalPath(char *path);
char *stripInvalidChars(char *str);
void load_auto_dol(int argc, char *argv[]);
void print_debug(const char *fmt, ...);
bool update_recent();
bool is_recent_entry(char *entry);
int find_existing_entry(char *entry, bool load);
bool deleteFileOrDir(file_handle* entry);
int formatBytes(char *string, off_t count, blksize_t blocksize, bool metric);

#endif 
