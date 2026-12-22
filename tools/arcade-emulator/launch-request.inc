/* Single-use Arcade launch request for native GameCube RetroArch.
 * Included by platform_gekko.c after storage volumes have been defined. */
#ifdef HW_DOL
#ifdef SWISS_ARCADE_CORE_FILE
#include <strings.h>

#define SWISS_PATH_CAPACITY 1025 /* 1023 path bytes, LF, NUL */
static char swiss_trace_path[192];
static char swiss_launch_exe[SWISS_PATH_CAPACITY];
static char swiss_launch_rom[SWISS_PATH_CAPACITY];
static int swiss_launch_attempted;

static int swiss_line(FILE *fp, char *out, size_t cap)
{
   size_t len;
   if (!fgets(out, cap, fp))
      return 0;
   len = strlen(out);
   if (!len || out[len - 1] != '\n')
      return 0;
   out[--len] = '\0';
   return len && !strchr(out, '\r');
}

static int swiss_same_volume(const char *path, const char *volume)
{
   size_t len = strlen(volume);
   return !strncmp(path, volume, len) && path[len] == ':' &&
          path[len + 1] == '/' && path[len + 2] != '\0';
}

static int swiss_parse_request(FILE *fp, const char *volume)
{
   char header[32];
   const char *basename;
   size_t len;
   if (!swiss_line(fp, header, sizeof(header)) || strcmp(header, "SWISSBOOT1") ||
       !swiss_line(fp, swiss_launch_exe, sizeof(swiss_launch_exe)) ||
       !swiss_line(fp, swiss_launch_rom, sizeof(swiss_launch_rom)) ||
       fgetc(fp) != EOF || ferror(fp) ||
       !swiss_same_volume(swiss_launch_exe, volume) ||
       !swiss_same_volume(swiss_launch_rom, volume))
      return 0;

   basename = strrchr(swiss_launch_exe, '/');
   if (!basename || strcasecmp(basename + 1, SWISS_ARCADE_CORE_FILE))
      return 0;
   len = strlen(swiss_launch_rom);
   return len > 4 && !strcasecmp(swiss_launch_rom + len - 4, ".zip");
}

static void swiss_trace_open(const char *volume)
{
   FILE *fp;
   snprintf(swiss_trace_path, sizeof(swiss_trace_path),
         "%s:/emulators/retroarch/%s.launch.log", volume, SWISS_ARCADE_CORE_FILE);
   fp = fopen(swiss_trace_path, "w");
   if (fp)
   {
      fprintf(fp, "Swiss Arcade launch protocol 1\ncore=%s\n",
            SWISS_ARCADE_CORE_FILE);
      fclose(fp);
   }
}
#endif

/* Record a diagnostic after each relevant stage, flushing by closing.
 * No global log settings are modified. Non-arcade builds are untouched. */
void gk_swiss_arcade_trace(const char *stage, const char *value, int result)
{
#ifdef SWISS_ARCADE_CORE_FILE
   FILE *fp;
   if (!swiss_trace_path[0])
      return;
   fp = fopen(swiss_trace_path, "a");
   if (fp)
   {
      fprintf(fp, "%s=%d%s%s\n", stage, result, value ? " " : "", value ? value : "");
      fclose(fp);
   }
#else
   (void)stage; (void)value; (void)result;
#endif
}

#ifdef SWISS_ARCADE_CORE_FILE
/* Check mounted volumes once, even if the original argv was lost.
 * Never choose arbitrarily if two different cards contain pending requests. */
static const char *swiss_launch_read(int argc, char *argv[])
{
   unsigned i;
   int selected = -1, first_mounted = -1, matches = 0;
   char request[192];
   FILE *fp = NULL;
   int valid;

   if (swiss_launch_attempted++)
      return NULL;

   for (i = 0; i < VOL_COUNT; ++i)
   {
      if (!volumes[i].mounted)
         continue;
      if (first_mounted < 0)
         first_mounted = i;
      snprintf(request, sizeof(request), "%s:/emulators/retroarch/%s.launch",
            volumes[i].name, SWISS_ARCADE_CORE_FILE);
      fp = fopen(request, "rb");
      if (fp)
      {
         ++matches;
         selected = i;
         fclose(fp);
      }
   }

   if (matches != 1)
   {
      if (first_mounted >= 0)
      {
         swiss_trace_open(volumes[first_mounted].name);
         gk_swiss_arcade_trace("request_count", NULL, matches);
         gk_swiss_arcade_trace("loader_argc", argc > 0 && argv ? argv[0] : NULL, argc);
      }
      return NULL;
   }

   swiss_trace_open(volumes[selected].name);
   gk_swiss_arcade_trace("loader_argc", argc > 0 && argv ? argv[0] : NULL, argc);
   snprintf(request, sizeof(request), "%s:/emulators/retroarch/%s.launch",
         volumes[selected].name, SWISS_ARCADE_CORE_FILE);
   fp = fopen(request, "rb");
   if (!fp)
   {
      gk_swiss_arcade_trace("request_open", request, 0);
      return NULL;
   }
   valid = swiss_parse_request(fp, volumes[selected].name);
   if (fclose(fp))
      valid = 0;
   gk_swiss_arcade_trace("request_valid", request, valid);
   /* Consume before running the ROM, including invalid requests. */
   if (unlink(request))
   {
      gk_swiss_arcade_trace("request_consumed", request, 0);
      return NULL;
   }
   gk_swiss_arcade_trace("request_consumed", request, 1);
   if (!valid)
      return NULL;

   gk_swiss_arcade_trace("executable", swiss_launch_exe, 1);
   fp = fopen(swiss_launch_rom, "rb");
   if (!fp)
   {
      gk_swiss_arcade_trace("rom_readable", swiss_launch_rom, 0);
      return NULL;
   }
   fclose(fp);
   gk_swiss_arcade_trace("rom_readable", swiss_launch_rom, 1);
   return swiss_launch_rom;
}
#endif
#endif
