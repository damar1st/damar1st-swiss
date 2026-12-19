#include <fnmatch.h>
#include <gccore.h>
#include <stdarg.h>
#include <stdlib.h>
#include "swiss.h"
#include "main.h"
#include "dvd.h"
#include "files.h"
#include "devices/filemeta.h"

static file_handle** sortedDirEntries;
static file_handle* curDirEntries;  // all the files in the current dir
static int sortedDirEntryCount;
static int curDirEntryCount;		// count of files in the current dir

int fileComparator(const void *a1, const void *b1)
{
	const file_handle* a = *(const file_handle **)a1;
	const file_handle* b = *(const file_handle **)b1;
	
	if((devices[DEVICE_CUR] == &__device_dvd) && ((dvdDiscTypeInt == ISO9660_GAMECUBE_DISC) || (dvdDiscTypeInt == GAMECUBE_DISC) || (dvdDiscTypeInt == MULTIDISC_DISC)))
	{
		if(a->size == DISC_SIZE && a->fileBase == 0)
			return -1;
		if(b->size == DISC_SIZE && b->fileBase == 0)
			return 1;
	}
	
	if(a->fileType != b->fileType)
		return b->fileType - a->fileType;

	return strcasecmp(a->name, b->name);
}

// Keep parent entries and folders first, but sort each group by the name
// shown in the themed browser rather than by full paths or FAT entry order.
typedef struct {
	file_handle *file;
	const char *label;
	char *ownedTitle;
} library_sort_entry;

// ROM collections commonly prefix filenames with a release/catalog number.
// Only use this as a sort key; never rewrite the actual name or banner title.
static const char *skipLibraryIndex(const char *label)
{
	const char *start = label;
	while (*start == ' ' || *start == '\t')
		++start;
	const char *end = start;
	while (*end >= '0' && *end <= '9')
		++end;
	size_t digits = end - start;
	if (digits < 3 || digits > 5)
		return label;

	// Recognize 001 Title, 001-Title, 001_Title, 001. Title,
	// and typical four/five-digit collection indices. Keep ordinary
	// four-digit titles followed by just a space (e.g. 1942 Remake).
	const char *tail = end;
	bool punctuation = false;
	while (*tail == ' ' || *tail == '\t' || *tail == '-' ||
	       *tail == '_' || *tail == '.') {
		if (*tail == '-' || *tail == '_' || *tail == '.')
			punctuation = true;
		++tail;
	}
	if (tail == end || !*tail || (digits > 3 && *start != '0' && !punctuation))
		return label;

	// A bare numbered ROM such as 001.zip has no title after its index.
	const char *extension = strrchr(label, '.');
	if (extension && tail >= extension)
		return label;
	return tail;
}

static int libraryFileComparator(const void *p1, const void *p2)
{
	const library_sort_entry *a = p1, *b = p2;
	if (a->file->fileType != b->file->fileType)
		return b->file->fileType - a->file->fileType;
	const char *left = a->label, *right = b->label;
	while (*left == ' ' || *left == '\t') ++left;
	while (*right == ' ' || *right == '\t') ++right;
	int result = strcasecmp(left, right);
	if (result)
		return result;
	return strcmp(a->file->name, b->file->name);
}

static bool sortLibraryEntries(file_handle **entries, int count)
{
	char *path = getDevicePath(curDir.name);
	if (!isGameSystemPath(curDir.name) && strcasecmp(path, "/games") && strcasecmp(path, "/games/"))
		return false;
	if (count <= 1)
		return true;
	library_sort_entry *keys = calloc(count, sizeof(*keys));
	if (!keys)
		return false;
	bool localSD = devices[DEVICE_CUR] == &__device_sd_a ||
	               devices[DEVICE_CUR] == &__device_sd_b ||
	               devices[DEVICE_CUR] == &__device_sd_c;
	for (int i = 0; i < count; ++i) {
		file_handle *file = entries[i];
		const char *label = getRelativePath(file->name, curDir.name);
		if (file->fileType == IS_DIR) {
			const char *consoleName = getConsoleFolderName(file->name);
			if (consoleName)
				label = consoleName;
		} else if (file->fileType == IS_FILE && localSD &&
		           (endsWith(file->name, ".gcm") || endsWith(file->name, ".iso") ||
		            endsWith(file->name, ".fdi"))) {
			char title[256];
			if (copyGameCubeDisplayTitle(file, title, sizeof(title))) {
				keys[i].ownedTitle = strdup(title);
				if (keys[i].ownedTitle)
					label = keys[i].ownedTitle;
			}
		}
		// Banner titles and console folder names already contain the real title.
		if (file->fileType == IS_FILE && !keys[i].ownedTitle)
			label = skipLibraryIndex(label);
		keys[i].file = file;
		keys[i].label = label;
	}
	qsort(keys, count, sizeof(*keys), libraryFileComparator);
	for (int i = 0; i < count; ++i) {
		entries[i] = keys[i].file;
		free(keys[i].ownedTitle);
	}
	free(keys);
	return true;
}

int sortFiles(file_handle* dir, int numFiles, file_handle*** sortedDir)
{
	int i = 0;
	file_handle** dirEntries = calloc(numFiles, sizeof(file_handle*));
	if(dirEntries) {
		for(int j = 0; j < numFiles; j++) {
			switch(dir[j].fileType) {
				case IS_FILE: {
					// These library folders contain playable files only; other folders remain a normal file browser.
					char *path = getDevicePath(dir[j].name);
					game_system_path_t system = getGameSystemPath(dir[j].name);
					if(system == GAME_SYSTEM_PATH_GB) {
						if(!isGameBoyROM(dir[j].name))
							continue;
					}
					else if(system == GAME_SYSTEM_PATH_MD || system == GAME_SYSTEM_PATH_SMS ||
					        system == GAME_SYSTEM_PATH_GG) {
						if(!isSegaROM(dir[j].name))
							continue;
					}
					else if(system == GAME_SYSTEM_PATH_NES || system == GAME_SYSTEM_PATH_SNES) {
						if(!isNintendoROM(dir[j].name))
							continue;
					}
					else if(system == GAME_SYSTEM_PATH_GC) {
						if(!endsWith(path, ".iso") && !endsWith(path, ".gcm") &&
						   !endsWith(path, ".fdi") && !endsWith(path, ".tgc") &&
						   !endsWith(path, "/default.dol"))
							continue;
					}
					else if(!checkExtension(dir[j].name, devices[DEVICE_CUR]->extraExtensions))
						continue;
				}
				case IS_DIR:
					if(!swissSettings.showHiddenFiles && ((dir[j].fileAttrib & ATTRIB_HIDDEN) || *getRelativeName(dir[j].name) == '.'))
						continue;
				default:
					break;
			}
			dirEntries[i++] = &dir[j];
		}
		if (!sortLibraryEntries(dirEntries, i))
			qsort(dirEntries, i, sizeof(file_handle*), fileComparator);
	}
	*sortedDir = dirEntries;
	return i;
}

void freeFiles() {
	free(sortedDirEntries);
	sortedDirEntries = NULL;
	sortedDirEntryCount = 0;
	if(curDirEntries) {
		for(int i = 0; i < curDirEntryCount; i++) {
			if(curDirEntries[i].meta) {
				meta_free(curDirEntries[i].meta);
				curDirEntries[i].meta = NULL;
			}
			devices[DEVICE_CUR]->closeFile(&curDirEntries[i]);
		}
		free(curDirEntries);
		curDirEntries = NULL;
		curDirEntryCount = 0;
	}
}

void scanFiles() {
	freeFiles();
	// Read the directory/device TOC
	print_debug("Reading directory: %s\n",curDir.name);
	curDirEntryCount = devices[DEVICE_CUR]->readDir(&curDir, &curDirEntries, -1);
	if(!fnmatch(swissSettings.flattenDir, curDir.name, FNM_PATHNAME | FNM_CASEFOLD)) {
		for(int i = 0; i < curDirEntryCount; i++) {
			if(curDirEntries[i].fileType == IS_DIR && !isGameSystemPath(curDirEntries[i].name)) {
				file_handle* dirEntries = NULL;
				int dirEntryCount = devices[DEVICE_CUR]->readDir(&curDirEntries[i], &dirEntries, -1);
				if(dirEntryCount > 1) {
					curDirEntryCount--; dirEntryCount--;
					curDirEntries = reallocarray(curDirEntries, curDirEntryCount + dirEntryCount, sizeof(file_handle));
					memmove(&curDirEntries[i + dirEntryCount], &curDirEntries[i + 1], (curDirEntryCount - i) * sizeof(file_handle));
					memmove(&curDirEntries[i], &dirEntries[1], dirEntryCount * sizeof(file_handle));
					curDirEntryCount += dirEntryCount; i--;
				}
				free(dirEntries);
			}
		}
	}
	if(curDirEntryCount > 0) {
		char *pwd = getenv("PWD");
		if(pwd) setenv("OLDPWD", pwd, 1);
		pwd = getExternalPath(curDir.name);
		if(pwd) setenv("PWD", pwd, 1);
		free(pwd);
	}
	print_debug("Found %i entries\n",curDirEntryCount);
	sortedDirEntryCount = sortFiles(curDirEntries, curDirEntryCount, &sortedDirEntries);
	for(int i = 0; i < sortedDirEntryCount; i++) {
		if(!strcmp(sortedDirEntries[i]->name, curFile.name)) {
			curSelection = i;
			break;
		}
	}
	memcpy(&curFile, &curDir, sizeof(file_handle));
}

file_handle** getSortedDirEntries() {
	return sortedDirEntries;
}

file_handle* getCurrentDirEntries() {
	return curDirEntries;
}

int getSortedDirEntryCount() {
	return sortedDirEntryCount;
}

int getCurrentDirEntryCount() {
	return curDirEntryCount;
}

int getSortedDirEntryIndex(file_handle* file) {
	for(int i = 0; i < sortedDirEntryCount; i++) {
		if(file == sortedDirEntries[i]) {
			return i;
		}
	}
	return 0;
}

u64 getCurrentDirSize() {
	u64 curDirSize = 0LL;
	for(int i = 0; i < curDirEntryCount; i++) {
		curDirSize += curDirEntries[i].size;
	}
	return curDirSize;
}

size_t concat_path(char *pathName, const char *dirName, const char *baseName)
{
	size_t len;

	if (pathName == dirName)
		len = strlen(pathName);
	else
		len = strlcpy(pathName, dirName, PATHNAME_MAX);

	if (len >= PATHNAME_MAX)
		return len;

	if (len) {
		if (pathName[len - 1] != '/' && baseName[0] != '/') {
			if (len + 1 >= PATHNAME_MAX)
				return len + 1 + strlen(baseName);

			pathName[len++] = '/';
			pathName[len] = '\0';
		} else if (pathName[len - 1] == '/' && baseName[0] == '/')
			baseName++;
	}

	return strlcat(pathName, baseName, PATHNAME_MAX);
}

size_t concatf_path(char *pathName, const char *dirName, const char *baseName, ...)
{
	size_t len;

	if (pathName == dirName)
		len = strlen(pathName);
	else
		len = strlcpy(pathName, dirName, PATHNAME_MAX);

	if (len >= PATHNAME_MAX)
		return len;

	if (len) {
		if (pathName[len - 1] != '/' && baseName[0] != '/') {
			if (len + 1 >= PATHNAME_MAX) {
				va_list args;
				va_start(args, baseName);
				len += vsnprintf(NULL, 0, baseName, args);
				va_end(args);
				return len + 1;
			}

			pathName[len++] = '/';
			pathName[len] = '\0';
		} else if (pathName[len - 1] == '/' && baseName[0] == '/')
			baseName++;
	}

	va_list args;
	va_start(args, baseName);
	len += vsnprintf(pathName + len, PATHNAME_MAX - len, baseName, args);
	va_end(args);
	return len;
}

// Either renames a path to a new one, or creates one.
void ensure_path(int deviceSlot, char *path, char *oldPath, bool hidden) {
	file_handle fhFullPath = { .fileType = IS_DIR };
	concat_path(fhFullPath.name, devices[deviceSlot]->initial->name, path);
	if(oldPath) {
		file_handle fhOldFullPath = { .fileType = IS_DIR };
		concat_path(fhOldFullPath.name, devices[deviceSlot]->initial->name, oldPath);
		if(devices[deviceSlot]->renameFile) {
			if(devices[deviceSlot]->renameFile(&fhOldFullPath, fhFullPath.name)) {
				if(devices[deviceSlot]->makeDir) {
					devices[deviceSlot]->makeDir(&fhFullPath);
				}
			}
		}
		else if(devices[deviceSlot]->makeDir) {
			devices[deviceSlot]->makeDir(&fhFullPath);
		}
	}
	else if(devices[deviceSlot]->makeDir) {
		devices[deviceSlot]->makeDir(&fhFullPath);
	}
	if(devices[deviceSlot]->hideFile) {
		devices[deviceSlot]->hideFile(&fhFullPath, hidden);
	}
}
