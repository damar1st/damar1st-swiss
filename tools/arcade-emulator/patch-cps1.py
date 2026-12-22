#!/usr/bin/env python3
"""CPS-1-only startup diagnostics and defensive error handling on GameCube."""
from pathlib import Path
import re

def replace_once(path, old, new):
    text = path.read_text()
    if text.count(old) != 1:
        raise SystemExit(f"Unexpected CPS-1 source in {path}: {old[:80]}")
    path.write_text(text.replace(old, new))

core = Path("src/burner/libretro/libretro.cpp")
zipfn = Path("src/burner/zipfn.cpp")

replace_once(core, '#include <ctype.h>', '''#include <ctype.h>

/* Defined by the Swiss native GameCube frontend. */
extern "C" void gk_swiss_arcade_trace(const char*, const char*, int);
#define FBA_TRACE(stage, value, result) gk_swiss_arcade_trace(stage, value, result)''')
replace_once(core, '''   if (!info)
      return false;

   extract_basename(basename, info->path, sizeof(basename));''', '''   FBA_TRACE("fba_load_enter", info ? info->path : NULL, info && info->path);
   if (!info || !info->path || !*info->path)
      return false;

   extract_basename(basename, info->path, sizeof(basename));''')
replace_once(core, '''   extract_directory(g_rom_dir, info->path, sizeof(g_rom_dir));

   const char *dir = NULL;''', '''   extract_directory(g_rom_dir, info->path, sizeof(g_rom_dir));
   FBA_TRACE("fba_rom_id", basename, 1);
   FBA_TRACE("fba_rom_dir", g_rom_dir, 1);

   const char *dir = NULL;''')
# The old core assumes the frontend always provides a log callback.
for msg in (
    'log_cb(RETRO_LOG_INFO, "Setting save dir to %s\\n", g_save_dir);',
    'log_cb(RETRO_LOG_ERROR, "Save dir not defined => use roms dir %s\\n", g_save_dir);',
    'log_cb(RETRO_LOG_INFO, "Setting system dir to %s\\n", g_system_dir);',
    'log_cb(RETRO_LOG_ERROR, "System dir not defined => use roms dir %s\\n", g_system_dir);',
):
    replace_once(core, "      " + msg, "      if (log_cb)\n         " + msg)
replace_once(core, '''   unsigned i = BurnDrvGetIndexByName(basename);
   if (i < nBurnDrvCount)''', '''   FBA_TRACE("fba_save_dir", g_save_dir, 1);
   FBA_TRACE("fba_system_dir", g_system_dir, 1);
   unsigned i = BurnDrvGetIndexByName(basename);
   FBA_TRACE("fba_driver_found", basename, i < nBurnDrvCount);
   if (i < nBurnDrvCount)''')
replace_once(core, '''      check_variables(true);

      if (!fba_init(i, basename))''', '''      FBA_TRACE("fba_options_enter", NULL, 1);
      check_variables(true);
      FBA_TRACE("fba_options_done", NULL, 1);

      if (!fba_init(i, basename))''')
# Guard old option getters that can return a NULL value.
s = core.read_text()
s, n = re.subn(r'environ_cb\(RETRO_ENVIRONMENT_GET_VARIABLE, &var\)\)(\s*\n)', r'environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value)\1', s)
if n < 1:
    raise SystemExit("Expected legacy null-unsafe core option checks")
core.write_text(s)
replace_once(core, '''   nBurnDrvActive = driver;

   if (!open_archive())
      return false;''', '''   nBurnDrvActive = driver;
   FBA_TRACE("fba_archive_enter", game_zip_name, 1);
   if (!open_archive())
   {
      FBA_TRACE("fba_archive_result", game_zip_name, 0);
      return false;
   }
   FBA_TRACE("fba_archive_result", game_zip_name, 1);''')
replace_once(core, '''   g_rom_count = 0;
   while (!BurnDrvGetRomInfo(&g_find_list[g_rom_count].ri, g_rom_count))
      g_rom_count++;

   g_find_list_path.clear();''', '''   g_rom_count = 0;
   while (g_rom_count < sizeof(g_find_list) / sizeof(g_find_list[0])
         && !BurnDrvGetRomInfo(&g_find_list[g_rom_count].ri, g_rom_count))
      g_rom_count++;
   FBA_TRACE("fba_rom_count", NULL, g_rom_count);
   if (!g_rom_count || g_rom_count == sizeof(g_find_list) / sizeof(g_find_list[0]))
      return false;

   g_find_list_path.clear();
   FBA_TRACE("fba_archive_list_cleared", NULL, 1);''')
replace_once(core, '''      if (ZipOpen(path) != 0)
      {''', '''      FBA_TRACE("fba_zip_open_enter", path, 1);
      int zip_result = ZipOpen(path);
      FBA_TRACE("fba_zip_open_result", path, zip_result);
      if (zip_result != 0)
      {''')
replace_once(core, '''      ZipClose();

      g_find_list_path.push_back(path);
   }''', '''      ZipClose();

      g_find_list_path.push_back(path);
      FBA_TRACE("fba_zip_registered", path, 1);
   }''')
replace_once(core, '''      ZipEntry *list = NULL;
      int count;
      ZipGetList(&list, &count);''', '''      ZipEntry *list = NULL;
      int count = 0;
      FBA_TRACE("fba_zip_list_enter", g_find_list_path[z].c_str(), 1);
      int list_result = ZipGetList(&list, &count);
      FBA_TRACE("fba_zip_list_result", NULL, list_result);
      FBA_TRACE("fba_zip_entries", NULL, count);
      if (list_result != 0 || !list || count <= 0)
      {
         if (list)
            free_archive_list(list, count);
         ZipClose();
         return false;
      }''')
replace_once(zipfn, '''if (List == NULL) { unzClose(Zip); return 1; }''', '''if (List == NULL) { ZipClose(); return 1; }''')
replace_once(zipfn, '''if (nRet != UNZ_OK) { unzClose(Zip); return 1; }

		/* Step through all of the files, until we get to the end */''', '''if (nRet != UNZ_OK) { free(List); ZipClose(); return 1; }

		/* Step through all of the files, until we get to the end */''')
replace_once(core, '''         if(!(g_find_list[i].ri.nType & BRF_OPT))
            return false;''', '''         if(!(g_find_list[i].ri.nType & BRF_OPT))
         {
            char crc[48];
            snprintf(crc, sizeof(crc), "index=%u CRC=%08lx", i,
                  (unsigned long)g_find_list[i].ri.nCrc);
            FBA_TRACE("fba_required_rom_missing", crc, 0);
            return false;
         }''')
replace_once(core, '''   BurnDrvInit();

   if (log_cb)
      log_cb(RETRO_LOG_INFO, "[FBA] Game: %s\\n", game_zip_name);''', '''   FBA_TRACE("fba_driver_init_enter", game_zip_name, 1);
   int init_result = BurnDrvInit();
   FBA_TRACE("fba_driver_init_result", game_zip_name, init_result);
   if (init_result)
      return false;

   if (log_cb)
      log_cb(RETRO_LOG_INFO, "[FBA] Game: %s\\n", game_zip_name);''')
replace_once(core, '''      driver_inited = true;
      analog_controls_enabled = init_input();''', '''      driver_inited = true;
      FBA_TRACE("fba_input_init_enter", NULL, 1);
      analog_controls_enabled = init_input();
      FBA_TRACE("fba_input_init_done", NULL, 1);''')
replace_once(core, '''      g_fba_frame = (uint16_t*)malloc(0x400 * 0x400 * sizeof(uint16_t));

      retval = true;''', '''      g_fba_frame = (uint16_t*)malloc(0x400 * 0x400 * sizeof(uint16_t));
      FBA_TRACE("fba_frame_allocated", NULL, g_fba_frame != NULL);
      if (!g_fba_frame)
         return false;

      retval = true;''')
replace_once(core, '''   InpDIPSWInit();

   return retval;''', '''   FBA_TRACE("fba_dips_enter", NULL, retval);
   if (retval)
      InpDIPSWInit();
   FBA_TRACE("fba_load_return", NULL, retval);
   return retval;''')

# Replace the old stdio ZIP reader on this GameCube core. Only the
# compressed archive is cached, and it is released after driver init.
backend = Path(__file__).resolve().with_name("cps1-zip-io.inc")
Path("src/burner/swiss_zip_io.inc").write_text(backend.read_text())
replace_once(zipfn, '#include "unzip.h"', '''#include "unzip.h"
#include "swiss_zip_io.inc"

void SwissZipCacheRelease(void)
{
   swiss_zip_drop_cache();
}''')
replace_once(zipfn, '''	sprintf(szFileName, "%s.zip", szZip);
	Zip = unzOpen(szFileName);''', '''	int path_len = snprintf(szFileName, sizeof(szFileName), "%s.zip", szZip);
	if (path_len < 0 || (size_t)path_len >= sizeof(szFileName))
		return 1;
	Zip = swiss_zip_open(szFileName);''')
replace_once(core, '''extern "C" void gk_swiss_arcade_trace(const char*, const char*, int);''', '''extern "C" void gk_swiss_arcade_trace(const char*, const char*, int);
extern void SwissZipCacheRelease(void);''')
replace_once(core, '''      if (!fba_init(i, basename))
         return false;''', '''      bool initialized = fba_init(i, basename);
      SwissZipCacheRelease();
      FBA_TRACE("fba_zip_cache_released", NULL, 1);
      if (!initialized)
         return false;''')
replace_once(core, '''void retro_deinit(void)
{''', '''void retro_deinit(void)
{
   SwissZipCacheRelease();''')

# Trace MiniZip itself; distinguish reader setup from parser failure.
unzip = Path("src/burner/unzip.c")
replace_once(unzip, '#include "unzip.h"', '''#include "unzip.h"
extern void gk_swiss_arcade_trace(const char*, const char*, int);''')
replace_once(unzip, '''   central_pos = unz64local_SearchCentralDir64(&us.z_filefunc,us.filestream);''', '''   gk_swiss_arcade_trace("zip_scan64_enter", NULL, 1);
   central_pos = unz64local_SearchCentralDir64(&us.z_filefunc,us.filestream);
   gk_swiss_arcade_trace("zip_scan64_result", NULL, central_pos != 0);''')
replace_once(unzip, '''      central_pos = unz64local_SearchCentralDir(&us.z_filefunc,us.filestream);''', '''      gk_swiss_arcade_trace("zip_scan32_enter", NULL, 1);
      central_pos = unz64local_SearchCentralDir(&us.z_filefunc,us.filestream);
      gk_swiss_arcade_trace("zip_scan32_result", NULL, central_pos != 0);''')
replace_once(unzip, '''   if( s != NULL)
   {
      *s=us;
      unzGoToFirstFile((unzFile)s);
   }
   return (unzFile)s;''', '''   if( s != NULL)
   {
      *s=us;
      unzGoToFirstFile((unzFile)s);
   }
   else
      ZCLOSE64(us.z_filefunc, us.filestream);
   return (unzFile)s;''')
