#include <fnmatch.h>
#include <stdarg.h>
#include <stdcountof.h>
#include <stdio.h>
#include <stdlib.h>
#include "swiss.h"
#include "main.h"
#include "util.h"
#include "dvd.h"
#include "aram/sidestep.h"
#include "devices/filemeta.h"


/* File name helper functions */
char *knownExtensions[] = {".bin", ".dol", ".dol+cli", ".elf", ".fpkg", ".fzn", ".gcm", ".gcz", ".iso", ".mp3", ".rvz", ".tgc", NULL};

char *endsWith(char *str, char *end) {
	size_t len_str = strlen(str);
	size_t len_end = strlen(end);
	if(len_str < len_end)
		return NULL;
	str += len_str - len_end;
	return !strcasecmp(str, end) ? str : NULL;
}

// Game Boy cartridge ROMs are launched through Enhanced mGBA.
bool isGameBoyROM(char *filename) {
	return endsWith(filename, ".gb") || endsWith(filename, ".gbc") || endsWith(filename, ".gba") ||
		(endsWith(filename, ".zip") && getGameBoyLibraryKind(filename) >= 0);
}

// Genesis Plus GX selects hardware by ROM extension, including the inner
// extension in a ZIP. Raw .bin files are only treated as Mega Drive ROMs.
bool isSegaROM(char *filename) {
	switch(getGameSystemPath(filename)) {
		case GAME_SYSTEM_PATH_MD:
			return endsWith(filename, ".md") || endsWith(filename, ".gen") ||
			       endsWith(filename, ".bin") || endsWith(filename, ".smd") ||
			       endsWith(filename, ".mdx") || endsWith(filename, ".zip");
		case GAME_SYSTEM_PATH_SMS:
			return endsWith(filename, ".sms") || endsWith(filename, ".zip");
		case GAME_SYSTEM_PATH_GG:
			return endsWith(filename, ".gg") || endsWith(filename, ".zip");
		default:
			return false;
	}
}

// Archives are routed by their console folder, never by ZIP alone.
bool isNintendoROM(char *filename) {
	switch(getGameSystemPath(filename)) {
		case GAME_SYSTEM_PATH_NES:
			return endsWith(filename, ".nes") || endsWith(filename, ".fds") ||
			       endsWith(filename, ".unf") || endsWith(filename, ".unif") ||
			       endsWith(filename, ".nez") || endsWith(filename, ".zip");
		case GAME_SYSTEM_PATH_SNES:
			return endsWith(filename, ".sfc") || endsWith(filename, ".smc") ||
			       endsWith(filename, ".fig") || endsWith(filename, ".swc") ||
			       endsWith(filename, ".bs") || endsWith(filename, ".zip");
		default:
			return false;
	}
}

bool isN64ROM(char *filename) {
	return getGameSystemPath(filename) == GAME_SYSTEM_PATH_N64 &&
	       (endsWith(filename, ".z64") || endsWith(filename, ".n64") ||
	        endsWith(filename, ".v64") || endsWith(filename, ".zip"));
}

// PS1 images are never executable DOL/BIN or GameCube images inside this library.
bool isPS1Disc(char *filename) {
	return getGameSystemPath(filename) == GAME_SYSTEM_PATH_PS1 &&
	       (endsWith(filename, ".cue") || endsWith(filename, ".bin") ||
	        endsWith(filename, ".img") || endsWith(filename, ".iso") ||
	        endsWith(filename, ".chd") || endsWith(filename, ".pbp"));
}

// Atari .bin and .zip files are ROMs only in the Atari library.
bool isAtariROM(char *filename) {
	return getGameSystemPath(filename) == GAME_SYSTEM_PATH_A2600 &&
	       (endsWith(filename, ".a26") || endsWith(filename, ".bin") || endsWith(filename, ".zip"));
}

// Arcade sets are passed intact to the selected core; never launch the Neo Geo BIOS.
bool isArcadeROM(char *filename) {
	return getGameSystemPath(filename) == GAME_SYSTEM_PATH_NEOGEO &&
	       endsWith(filename, ".zip") && strcasecmp(getRelativeName(filename), "neogeo.zip");
}

// Prefer HuCards and complete CD descriptors/images. Companion CD tracks
// (.bin/.img/.sub) must stay beside their descriptor, not appear as games.
bool isPCEROM(char *filename) {
	if (getGameSystemPath(filename) != GAME_SYSTEM_PATH_PCE) return false;
	const char *name = getRelativeName(filename);
	if (!strcasecmp(name, "syscard1.pce") || !strcasecmp(name, "syscard2.pce") ||
	    !strcasecmp(name, "syscard3.pce") || !strcasecmp(name, "gexpress.pce"))
		return false;
	return endsWith(filename, ".pce") || endsWith(filename, ".zip") ||
	       endsWith(filename, ".cue") || endsWith(filename, ".ccd") ||
	       endsWith(filename, ".chd");
}

bool canLoadFileType(char *filename, char **extraExtensions) {
	game_system_path_t system = getGameSystemPath(filename);
	if (system == GAME_SYSTEM_PATH_PS1) return isPS1Disc(filename);
	if (system == GAME_SYSTEM_PATH_NEOGEO) return isArcadeROM(filename);
	if (system == GAME_SYSTEM_PATH_PCE) return isPCEROM(filename);
	if(isGameBoyROM(filename) || isSegaROM(filename) || isNintendoROM(filename) || isN64ROM(filename) || isAtariROM(filename))
		return true;
	char **ext;
	if(extraExtensions) {
		for(ext = extraExtensions; *ext; ext++) {
			if(endsWith(filename, *ext)) {
				return !is_rom_name(filename);
			}
		}
	}
	for(ext = knownExtensions; *ext; ext++) {
		if(endsWith(filename, *ext)) {
			return !is_rom_name(filename);
		}
	}
	return false;
}

bool checkExtension(char *filename, char **extraExtensions) {
	if(!swissSettings.hideUnknownFileTypes)
		return true;
	return canLoadFileType(filename, extraExtensions);
}

char *getRelativeName(char *path)
{
	char *chr = strrchr(path, '/');
	if (!chr) chr = strchr(path, ':');
	return chr ? chr + 1 : path;
}

char *getRelativePath(char *path, char *parentPath)
{
	size_t len = strlen(parentPath);

	if (!strncmp(path, parentPath, len)) {
		if (parentPath[len - 1] == '/')
			return path + len;
		else if (path[len] == '/')
			return path + len + 1;
	}

	return path;
}

bool getParentPath(char *path, char *parentPath)
{
	if (path != parentPath)
		strcpy(parentPath, path);

	char *first = strchr(parentPath, '/');
	char *last = strrchr(parentPath, '/');

	if (!first || first[1] == '\0')
		return true;
	if (first == last)
		first[1] = '\0';
	else last[0] = '\0';
	return false;
}

char *getDevicePath(char *path)
{
	char *chr = strchr(path, ':');
	return chr ? chr + 1 : path;
}

// Identify a system library by its first folder under /games.
// Use the same aliases for flattening, filtering and archived Game Boy icons.
typedef struct {
	const char *name;
	game_system_path_t type;
	int gbKind; // 0 = GB, 1 = GBC, 2 = GBA, -1 = not a Game Boy library
} game_system_path_info;

static const game_system_path_info *findGameSystemPath(char *path)
{
	static const game_system_path_info systems[] = {
		{"gc", GAME_SYSTEM_PATH_GC, -1}, {"gamecube", GAME_SYSTEM_PATH_GC, -1}, {"game cube", GAME_SYSTEM_PATH_GC, -1},
		{"gb", GAME_SYSTEM_PATH_GB, 0}, {"gameboy", GAME_SYSTEM_PATH_GB, 0}, {"game boy", GAME_SYSTEM_PATH_GB, 0},
		{"gbc", GAME_SYSTEM_PATH_GB, 1}, {"gameboycolor", GAME_SYSTEM_PATH_GB, 1},
		{"gameboy color", GAME_SYSTEM_PATH_GB, 1}, {"game boy color", GAME_SYSTEM_PATH_GB, 1},
		{"gba", GAME_SYSTEM_PATH_GB, 2}, {"gameboyadvance", GAME_SYSTEM_PATH_GB, 2},
		{"gameboy advance", GAME_SYSTEM_PATH_GB, 2}, {"game boy advance", GAME_SYSTEM_PATH_GB, 2},
		{"md", GAME_SYSTEM_PATH_MD, -1}, {"megadrive", GAME_SYSTEM_PATH_MD, -1},
		{"mega drive", GAME_SYSTEM_PATH_MD, -1}, {"genesis", GAME_SYSTEM_PATH_MD, -1},
		{"sms", GAME_SYSTEM_PATH_SMS, -1}, {"mastersystem", GAME_SYSTEM_PATH_SMS, -1},
		{"master system", GAME_SYSTEM_PATH_SMS, -1}, {"sega master system", GAME_SYSTEM_PATH_SMS, -1},
		{"gg", GAME_SYSTEM_PATH_GG, -1}, {"gamegear", GAME_SYSTEM_PATH_GG, -1},
		{"game gear", GAME_SYSTEM_PATH_GG, -1}, {"sega game gear", GAME_SYSTEM_PATH_GG, -1},
		{"nes", GAME_SYSTEM_PATH_NES, -1}, {"famicom", GAME_SYSTEM_PATH_NES, -1},
		{"nintendo nes", GAME_SYSTEM_PATH_NES, -1},
		{"snes", GAME_SYSTEM_PATH_SNES, -1}, {"super nintendo", GAME_SYSTEM_PATH_SNES, -1},
		{"super famicom", GAME_SYSTEM_PATH_SNES, -1},
		{"n64", GAME_SYSTEM_PATH_N64, -1}, {"nintendo 64", GAME_SYSTEM_PATH_N64, -1},
		{"a2600", GAME_SYSTEM_PATH_A2600, -1}, {"atari2600", GAME_SYSTEM_PATH_A2600, -1},
		{"atari 2600", GAME_SYSTEM_PATH_A2600, -1},
		{"ps1", GAME_SYSTEM_PATH_PS1, -1}, {"psx", GAME_SYSTEM_PATH_PS1, -1},
		{"playstation", GAME_SYSTEM_PATH_PS1, -1}, {"playstation 1", GAME_SYSTEM_PATH_PS1, -1},
		{"sony playstation", GAME_SYSTEM_PATH_PS1, -1}, {"sony playstation 1", GAME_SYSTEM_PATH_PS1, -1},
		{"arcade", GAME_SYSTEM_PATH_NEOGEO, -1}, {"neogeo", GAME_SYSTEM_PATH_NEOGEO, -1}, {"neo geo", GAME_SYSTEM_PATH_NEOGEO, -1},
		{"neo-geo", GAME_SYSTEM_PATH_NEOGEO, -1}, {"aes", GAME_SYSTEM_PATH_NEOGEO, -1},
		{"mvs", GAME_SYSTEM_PATH_NEOGEO, -1},
		{"pce", GAME_SYSTEM_PATH_PCE, -1}, {"pcengine", GAME_SYSTEM_PATH_PCE, -1},
		{"pc engine", GAME_SYSTEM_PATH_PCE, -1}, {"pc-engine", GAME_SYSTEM_PATH_PCE, -1},
		{"turbografx", GAME_SYSTEM_PATH_PCE, -1}, {"turbografx16", GAME_SYSTEM_PATH_PCE, -1},
		{"turbografx-16", GAME_SYSTEM_PATH_PCE, -1}, {"pc engine cd", GAME_SYSTEM_PATH_PCE, -1}
	};
	path = getDevicePath(path);
	if (strncasecmp(path, "/games/", sizeof("/games/") - 1))
		return NULL;
	path += sizeof("/games/") - 1;
	size_t len = strcspn(path, "/");
	for (int i = 0; i < countof(systems); i++) {
		if (strlen(systems[i].name) == len && !strncasecmp(path, systems[i].name, len))
			return &systems[i];
	}
	return NULL;
}

game_system_path_t getGameSystemPath(char *path)
{
	const game_system_path_info *info = findGameSystemPath(path);
	return info ? info->type : GAME_SYSTEM_PATH_NONE;
}

int getGameBoyLibraryKind(char *path)
{
	const game_system_path_info *info = findGameSystemPath(path);
	return info ? info->gbKind : -1;
}

bool isGameSystemPath(char *path)
{
	return getGameSystemPath(path) != GAME_SYSTEM_PATH_NONE;
}

// ROM collections commonly prefix filenames with a release/catalog number.
// Shared between sorting and presentation; never rewrite the actual name or banner title.
const char *stripLibraryNumber(const char *label)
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

// Only the actual top-level console folders get display aliases and icons.
int getConsoleFolderKind(char *path)
{
	const game_system_path_info *info = findGameSystemPath(path);
	if (!info)
		return -1;
	char *folder = getDevicePath(path) + sizeof("/games/") - 1;
	char *slash = strchr(folder, '/');
	if (slash && slash[1])
		return -1;
	switch (info->type) {
		case GAME_SYSTEM_PATH_GC: return CONSOLE_FOLDER_GC;
		case GAME_SYSTEM_PATH_GB: return CONSOLE_FOLDER_GB + info->gbKind;
		case GAME_SYSTEM_PATH_MD: return CONSOLE_FOLDER_MD;
		case GAME_SYSTEM_PATH_SMS: return CONSOLE_FOLDER_SMS;
		case GAME_SYSTEM_PATH_GG: return CONSOLE_FOLDER_GG;
		case GAME_SYSTEM_PATH_NES: return CONSOLE_FOLDER_NES;
		case GAME_SYSTEM_PATH_SNES: return CONSOLE_FOLDER_SNES;
		case GAME_SYSTEM_PATH_N64: return CONSOLE_FOLDER_N64;
		case GAME_SYSTEM_PATH_A2600: return CONSOLE_FOLDER_A2600;
		case GAME_SYSTEM_PATH_PS1: return CONSOLE_FOLDER_PS1;
		case GAME_SYSTEM_PATH_NEOGEO: return CONSOLE_FOLDER_NEOGEO;
		case GAME_SYSTEM_PATH_PCE: return CONSOLE_FOLDER_PCE;
		default: return -1;
	}
}

const char *getConsoleFolderName(char *path)
{
	static const char *names[CONSOLE_FOLDER_COUNT] = {
		"Nintendo GameCube", "Game Boy", "Game Boy Color", "Game Boy Advance",
		"Sega Mega Drive", "Sega Master System", "Sega Game Gear",
		"Nintendo NES", "Super Nintendo", "Nintendo 64", "Atari 2600", "Sony PlayStation",
		"Arcade", "PC Engine"
	};
	int kind = getConsoleFolderKind(path);
	return kind >= 0 ? names[kind] : NULL;
}

char *getExternalPath(char *path)
{
	static const struct {
		const char *internal;
		const char *external;
	} devices[] = {
		{ "ataa:/",  "carda:" },
		{ "atab:/",  "cardb:" },
		{ "atac:/",  "ata:"   },
		{ "fdffs:/", "flash:" },
		{ "fldrv:/", "dvd:"   },
		{ "gcldr:/", "dvd:"   },
		{ "kunai:/", "flash:" },
		{ "mcpa:/",  "carda:" },
		{ "mcpb:/",  "cardb:" },
		{ "mcpc:/",  "sd:"    },
		{ "sda:/",   "carda:" },
		{ "sdb:/",   "cardb:" },
		{ "sdc:/",   "sd:"    },
		{ "wkf:/",   "dvd:"   },
		{ NULL }
	};

	char *devicePath = getDevicePath(path);

	if (devicePath == path)
		return strdup(path);

	for (int i = 0; devices[i].internal; i++) {
		if (!strncmp(path, devices[i].internal, devicePath - path)) {
			char *newPath = malloc(strlen(devices[i].external) + strlen(devicePath) + 1);
			return strcat(strcpy(newPath, devices[i].external), devicePath);
		}
	}

	return strdup(path);
}

char stripbuffer[PATHNAME_MAX];
char *stripInvalidChars(char *str)
{
	char *dst = stripbuffer;

	for (char *src = str; *src; src++) {
		switch (*src) {
			case 0x00 ... 0x1F:
			case 0x7F:
				*dst++ = ' ';
				break;
			case '"':
			case '*':
			case '<':
			case '>':
				*dst++ = '\'';
				break;
			case '/':
			case ':':
			case '\\':
			case '|':
				if (src > str) {
					if (src[-1] != ' ' && src[1] == ' ')
						*dst++ = ' ';
					*dst++ = '-';
					if (src[-1] == ' ' && src[1] != ' ')
						*dst++ = ' ';
				}
				break;
			case '?':
				break;
			default:
				*dst++ = *src;
				break;
		}
	}

	*dst++ = '\0';
	return stripbuffer;
}

static const char git_tags[][sizeof(GIT_COMMIT)] = {
#include "tags.h"
};
/* Autoboot DOL from the current device, from the current autoboot_dols list */
static const char *autoboot_dols[] = {
	"*/swiss_r[1-9]*.dol",
	"atac:/[abxyz].dol",
	"atac:/start.dol",
	"atac:/ipl.dol",
	"sd[abc]:/[abxyz].dol",
	"sd[abc]:/start.dol",
	"sd[abc]:/ipl.dol",
	"sd[ab]:/AUTOEXEC.DOL",
	"*/boot.dol",
	"*/boot2.dol"
};
// emGBA reloads /AUTOEXEC.DOL without the CubiBoot environment.
// If this exact Swiss build is already running from that SD card, do not
// automatically chain back into the IPL on a homebrew return.
static bool has_current_sd_autoexec(file_handle *entries, int count) {
	char trailer[sizeof(GIT_COMMIT) - 1];
	for (int i = 0; i < count; i++) {
		if (fnmatch("sd[abc]:/AUTOEXEC.DOL", entries[i].name, FNM_PATHNAME | FNM_CASEFOLD))
			continue;
		DOLHEADER dolhdr;
		devices[DEVICE_CUR]->seekFile(&entries[i], 0, DEVICE_HANDLER_SEEK_SET);
		int size = 0;
		if (devices[DEVICE_CUR]->readFile(&entries[i], &dolhdr, DOLHDRLENGTH) == DOLHDRLENGTH) {
			devices[DEVICE_CUR]->seekFile(&entries[i], DOLSize(&dolhdr), DEVICE_HANDLER_SEEK_SET);
			size = devices[DEVICE_CUR]->readFile(&entries[i], trailer, sizeof(trailer));
		}
		devices[DEVICE_CUR]->closeFile(&entries[i]);
		if (size >= 7 && memcmp(GIT_COMMIT, trailer, size) == 0)
			return true;
	}
	return false;
}

void load_auto_dol(int argc, char *argv[]) {
	char trailer[sizeof(GIT_COMMIT) - 1]; // Don't include the NUL termination in the comparison
	int trailer_size;

	memcpy(&curDir, devices[DEVICE_CUR]->initial, sizeof(file_handle));
	scanFiles();
	file_handle *dirEntries = getCurrentDirEntries();
	int dirEntryCount = getCurrentDirEntryCount();
	bool homebrewReturn = argc <= 1 && !swissSettings.cubebootInvoked &&
		has_current_sd_autoexec(dirEntries, dirEntryCount);
	for (int f = 0; f < countof(autoboot_dols); f++) {
		if (homebrewReturn && !strcmp(autoboot_dols[f], "sd[abc]:/ipl.dol")) {
			continue;
		}
		for (int i = 0; i < dirEntryCount; i++) {
			if (!fnmatch(autoboot_dols[f], dirEntries[i].name, FNM_PATHNAME | FNM_CASEFOLD)) {
				DOLHEADER dolhdr;
				devices[DEVICE_CUR]->seekFile(&dirEntries[i], 0, DEVICE_HANDLER_SEEK_SET);
				if (devices[DEVICE_CUR]->readFile(&dirEntries[i], &dolhdr, DOLHDRLENGTH) == DOLHDRLENGTH) {
					// Official Swiss releases have the short commit hash appended to
					// the end of the DOL, compare it to our own to make sure we don't
					// bootloop the same version
					devices[DEVICE_CUR]->seekFile(&dirEntries[i], DOLSize(&dolhdr), DEVICE_HANDLER_SEEK_SET);
					trailer_size = devices[DEVICE_CUR]->readFile(&dirEntries[i], trailer, sizeof(trailer));
				} else {
					trailer_size = 0;
				}
				if ((*autoboot_dols[f] == '*' && trailer_size < 7) || (trailer_size >= 7 &&
					memcmp(GIT_COMMIT, trailer, trailer_size) != 0 &&
					memmem(git_tags, sizeof(git_tags), trailer, trailer_size) == NULL)) {
					boot_dol(&dirEntries[i], argc, argv);
				}
				devices[DEVICE_CUR]->closeFile(&dirEntries[i]);

				// If we've made it this far, we've already found an autoboot DOL,
				// the first one (boot.dol) is not cancellable, but the rest of the
				// list is
				if (padsButtonsHeld() & BUTTON_Y) {
					return;
				}
			}
		}
		if (swissSettings.cubebootInvoked) {
			return;
		}
	}
}

/* Print over USB Gecko if enabled */
void print_debug(const char *fmt, ...)
{
	if (swissSettings.sramBoot == SYS_BOOT_DEVELOPMENT) {
		va_list arglist;
		va_start(arglist, fmt);
		SYS_EnableGecko(swissSettings.enableUSBGecko - USBGECKO_MEMCARD_SLOT_A, swissSettings.waitForUSBGecko);
		SYS_Reportv(fmt, arglist);
		va_end(arglist);
	}
}

/* Update recent list with a new entry. */
bool update_recent() {
	// Off
	if(swissSettings.recentListLevel == 0) return false;
	
	int i, found_idx = -1, max_idx = RECENT_MAX-1;
	// See if this entry already exists in the recent list, if so, we'll move it to the top.
	for(i = 0; i < RECENT_MAX; i++) {
		if(swissSettings.recent[i][0] == 0) {
			max_idx = i;
			break;
		}
		if(!strcmp(&swissSettings.recent[i][0], &curFile.name[0])) {
			found_idx = i;
		}
	}
	
	// It's already at the top (or the recent list is set to "lazy" update mode), we have nothing to update, return.
	if(found_idx == 0 || (found_idx != -1 && swissSettings.recentListLevel == 1)) {
		return false;
	}
		
	// Move everything down
	max_idx = found_idx != -1 ? found_idx : max_idx;
	for(i = max_idx; i > 0; i--) {
		memset(&swissSettings.recent[i][0], 0, PATHNAME_MAX);
		strcpy(&swissSettings.recent[i][0], &swissSettings.recent[i-1][0]);
	}
	
	// Put our new entry at the top
	strcpy(&swissSettings.recent[0][0], &curFile.name[0]);
	return true;
}

bool is_recent_entry(char *entry) {
	if(swissSettings.recentListLevel > 0) {
		for(int i = 0; i < RECENT_MAX; i++) {
			if(!strcmp(swissSettings.recent[i], entry)) {
				return true;
			}
		}
	}
	return false;
}

int find_existing_entry(char *entry, bool load) {
	// get the device handler for it
	DEVICEHANDLER_INTERFACE *entryDevice = getDeviceFromPath(entry);
	if(entryDevice) {
		print_debug("Device required for entry [%s]\n", entryDevice->deviceName);
		
		// Init the device if it isn't one we were about to browse anyway
		if(devices[DEVICE_CUR] == entryDevice || !entryDevice->init(entryDevice->initial)) {
			freeFiles();
			if(devices[DEVICE_CUR] && devices[DEVICE_CUR] != entryDevice) {
				devices[DEVICE_PREV] = devices[DEVICE_CUR];
				devices[DEVICE_CUR]->deinit(devices[DEVICE_CUR]->initial);
			}
			// Attempt to read the directory the recent file lives in (required for 2 disc games)
			devices[DEVICE_CUR] = entryDevice;
			memcpy(&curDir, devices[DEVICE_CUR]->initial, sizeof(file_handle));
			getParentPath(entry, curDir.name);
			if(endsWith(entry, "/default.dol"))
				getParentPath(curDir.name, curDir.name);
			while(!isGameSystemPath(curDir.name) &&
				!fnmatch(swissSettings.flattenDir, curDir.name, FNM_PATHNAME | FNM_CASEFOLD | FNM_LEADING_DIR)
				&& fnmatch(swissSettings.flattenDir, curDir.name, FNM_PATHNAME | FNM_CASEFOLD) == FNM_NOMATCH)
				getParentPath(curDir.name, curDir.name);
			scanFiles();
			
			curMenuLocation = ON_FILLIST;
			curMenuSelection = 0;
			curSelection = 0;
			needsDeviceChange = 0;
			needsRefresh = 0;
			
			// Finally, read the actual file
			file_handle *dirEntries = getCurrentDirEntries();
			int dirEntryCount = getCurrentDirEntryCount();
			for(int i = 0; i < dirEntryCount; i++) {
				if(dirEntries[i].fileType == IS_DIR)
					populate_meta(&dirEntries[i]);
				if(!strcmp(entry, dirEntries[i].name)
				|| !fnmatch(entry, dirEntries[i].name, FNM_PATHNAME)) {
					curSelection = getSortedDirEntryIndex(&dirEntries[i]);
					if(dirEntries[i].fileType == IS_FILE && load) {
						populate_meta(&dirEntries[i]);
						memcpy(&curFile, &dirEntries[i], sizeof(file_handle));
						load_file();
						memcpy(&dirEntries[i], &curFile, sizeof(file_handle));
					}
					else if(dirEntries[i].fileType == IS_DIR) {
						memcpy(&curDir, &dirEntries[i], sizeof(file_handle));
						needsRefresh = 1;
					}
					return 0;
				}
			}
			return RECENT_ERR_ENT_MISSING;
		}
	}
	print_debug("Device was not found\n");
	return RECENT_ERR_DEV_MISSING;
}

bool deleteFileOrDir(file_handle* entry) {
	if(entry->fileType == IS_DIR) {
		print_debug("Entering dir for deletion: %s\n", entry);
		file_handle* dirEntries = NULL;
		int dirEntryCount = entry->device->readDir(entry, &dirEntries, -1);
		int i;
		for(i = 0; i < dirEntryCount; i++) {
			if(!deleteFileOrDir(&dirEntries[i])) {
				return false;
			}
		}
		if(dirEntries) free(dirEntries);
		print_debug("Finally, deleting empty directory: %s\n", entry);
		return !entry->device->deleteFile(entry);
	}
	if(entry->fileType == IS_FILE) {
		print_debug("Deleting file: %s\n", entry);
		return !entry->device->deleteFile(entry);
	}
	return true;	// IS_SPECIAL can be ignored.
}

int formatBytes(char *string, off_t count, blksize_t blocksize, bool metric)
{
	static const struct {
		const char *unit[2];
		double value[2];
	} units[] = {
		{{ "YiB", "YB" }, { 0x1p80, 1e24 }},
		{{ "ZiB", "ZB" }, { 0x1p70, 1e21 }},
		{{ "EiB", "EB" }, { 0x1p60, 1e18 }},
		{{ "PiB", "PB" }, { 0x1p50, 1e15 }},
		{{ "TiB", "TB" }, { 0x1p40, 1e12 }},
		{{ "GiB", "GB" }, { 0x1p30, 1e9 }},
		{{ "MiB", "MB" }, { 0x1p20, 1e6 }},
		{{ "KiB", "kB" }, { 0x1p10, 1e3 }},
		{{ NULL }}
	};

	if (blocksize) {
		blkcnt_t blocks = (count + blocksize - 1) / blocksize;

		for (int i = 0; units[i].unit[metric]; i++)
			if (count >= units[i].value[metric] - units[i + 1].value[metric] / 2)
				return sprintf(string, "%.3g %s (%jd blocks)", count / units[i].value[metric], units[i].unit[metric], (intmax_t)blocks);

		return sprintf(string, "%jd bytes (%jd blocks)", (intmax_t)count, (intmax_t)blocks);
	}

	for (int i = 0; units[i].unit[metric]; i++)
		if (count >= units[i].value[metric] - units[i + 1].value[metric] / 2)
			return sprintf(string, "%.3g %s", count / units[i].value[metric], units[i].unit[metric]);

	return sprintf(string, "%jd bytes", (intmax_t)count);
}
