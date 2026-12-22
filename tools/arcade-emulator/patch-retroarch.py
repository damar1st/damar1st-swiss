#!/usr/bin/env python3
"""Make the pinned GameCube RetroArch frontend accept Swiss argv and return cleanly."""
from pathlib import Path

def replace_once(path, old, new):
    p = Path(path)
    text = p.read_text()
    if text.count(old) != 1:
        raise SystemExit(f"Unexpected upstream code in {path}: {old[:80]}")
    p.write_text(text.replace(old, new))

power = "os/gekko/kernel/power.c"
replace_once(power, '#include <gekko/irq.h>', '#include <string.h>\n#include <gekko/irq.h>')
replace_once(power, '''static int loader_resident(void)
{
   return *(volatile uint32_t*)LOADER_STUB_MAGIC       == 0x53545542u
       && *(volatile uint32_t*)(LOADER_STUB_MAGIC + 4) == 0x48415858u;
}''', '''static int loader_resident(void)
{
   const volatile uint32_t *magic = (const volatile uint32_t*)LOADER_STUB_MAGIC;
   /* Wii/older loaders use +4; Swiss's GameCube stub uses +8. */
   return (magic[0] == 0x53545542u && magic[1] == 0x48415858u)
#if !GK_RVL
       || (magic[1] == 0x53545542u && magic[2] == 0x48415858u)
#endif
       ;
}
#if !GK_RVL
static unsigned char swiss_loader[0x1800] __attribute__((aligned(32)));
static int swiss_loader_valid;

void gk_save_loader_stub(void)
{
   swiss_loader_valid = loader_resident();
   if (swiss_loader_valid)
      memcpy(swiss_loader, (const void*)LOADER_STUB, sizeof(swiss_loader));
}

static void restore_loader_stub(void)
{
   if (swiss_loader_valid)
   {
      memcpy((void*)LOADER_STUB, swiss_loader, sizeof(swiss_loader));
      gk_dcache_flush((void*)LOADER_STUB, sizeof(swiss_loader));
      gk_icache_invalidate((void*)LOADER_STUB, sizeof(swiss_loader));
   }
}
#endif''')
replace_once(power, '''   gk_shutdown();
   if (loader_resident())''', '''   gk_shutdown();
#if !GK_RVL
   restore_loader_stub();
#endif
   if (loader_resident())''')
replace_once("os/gekko/kernel/kernel.h", "void gk_exit_after_crash(void);", "void gk_exit_after_crash(void);\n#if !GK_RVL\nvoid gk_save_loader_stub(void);\n#endif")
replace_once("os/gekko/kernel/boot.c", "   args_take();", "   args_take();\n#if !GK_RVL\n   gk_save_loader_stub();\n#endif")
front = "frontend/drivers/platform_gekko.c"
replace_once(front, '''   else if (*argc > 2 && argv[1]''', '''#ifdef HW_DOL
   else if (*argc == 2 && argv[1] && *argv[1] && *argv[1] != '-' && params)
   {
      /* Swiss passes one absolute content path, preserving ZIP ROM IDs. */
      static char path[PATH_MAX_LENGTH];
      loader_path(path, sizeof(path), argv[1]);
      params->content_path  = path;
      params->sram_path     = NULL;
      params->state_path    = NULL;
      params->config_path   = NULL;
      params->libretro_path = NULL;
      params->flags        &= ~(RARCH_MAIN_WRAP_FLAG_VERBOSE
                              | RARCH_MAIN_WRAP_FLAG_NO_CONTENT);
      params->flags        |= RARCH_MAIN_WRAP_FLAG_TOUCHED;
   }
#endif
   else if (*argc > 2 && argv[1]''')
replace_once(front, '''         volumes[i].mounted = 0;
      }
}''', '''         volumes[i].mounted = 0;
      }
#ifndef HW_RVL
   for (i = 0; i < VOL_COUNT; i++)
      if (volumes[i].open)
      {
         gk_sdgecko_close(volume_channel[i]);
         volumes[i].open = 0;
      }
#endif
}''')


# Reserve a bounded copy of the complete command line inside the GC DOL.
# Swiss patches this marker before ARAM copies the executable, so argv
# survives even if the old loader-owned command-line buffer is unavailable.
replace_once("os/gekko/boot/crt0.S", '''	.long	0,0,0,0,0,0

gk_start:''', '''	.long	0,0,0,0,0,0
#ifndef HW_RVL
	.long	0x53574953,0x53415247,2048
	.globl	gk_swiss_arg_size
gk_swiss_arg_size:
	.long	0
	.globl	gk_swiss_arg_data
gk_swiss_arg_data:
	.space	2048
#endif

gk_start:''')
boot = "os/gekko/kernel/boot.c"
replace_once(boot, "static char           *args_argv[ARGS_MAX + 1];", '''static char           *args_argv[ARGS_MAX + 1];
#if !GK_RVL
extern const uint32_t gk_swiss_arg_size;
extern const char gk_swiss_arg_data[2048];
static int swiss_inline_used;

/* Use the copied argc/argv explicitly, even on a crtmain that does not
 * forward the native __system_argv structure. */
void gk_swiss_override_args(int *argc, char ***argv)
{
   if (swiss_inline_used && args.argc > 0)
   {
      *argc = args.argc;
      *argv = args.argv;
   }
}
#endif''')
replace_once(boot, '''   uint32_t              p = (uint32_t)a->cmdline;
   int                 len = a->length;''', '''   const char           *cmdline = a->cmdline;
   uint32_t              p = (uint32_t)cmdline;
   int                 len = a->length;''')
replace_once(boot, '''   if (a->magic != GK_ARGV_MAGIC || len <= 0)
      return;
   switch (p >> 28)
   {
      case 0x8: case 0x9: case 0xc: case 0xd:
         break;
      default:
         return;
   }''', '''#if !GK_RVL
   if (gk_swiss_arg_size > 0 && gk_swiss_arg_size <= sizeof(gk_swiss_arg_data)
         && gk_swiss_arg_data[gk_swiss_arg_size - 1] == '\\0')
   {
      cmdline = gk_swiss_arg_data;
      len = (int)gk_swiss_arg_size;
      swiss_inline_used = 1;
   }
   else
#endif
   {
      if (a->magic != GK_ARGV_MAGIC || len <= 0)
         return;
      switch (p >> 28)
      {
         case 0x8: case 0x9: case 0xc: case 0xd:
            break;
         default:
            return;
      }
   }''')
replace_once(boot, "   memcpy(args_line, a->cmdline, len);", "   memcpy(args_line, cmdline, len);")
replace_once("retroarch.c", '''int main(int argc, char *argv[])
{
#ifdef HAVE_WINUSB_BIND''', '''int main(int argc, char *argv[])
{
#if defined(GEKKO_NATIVE) && defined(HW_DOL)
   extern void gk_swiss_override_args(int *argc, char ***argv);
   gk_swiss_override_args(&argc, &argv);
#endif
#ifdef HAVE_WINUSB_BIND''')


# Arcade uses a single-use file rather than depending on loader argv.
# The build matrix supplies the exact statically linked core identity.
import sys
arcade_cores = {"fbalpha2012", "fbalpha2012_neogeo",
                "fbalpha2012_cps1", "fbalpha2012_cps2"}
known_cores = arcade_cores | {"mednafen_pce_fast"}
if len(sys.argv) != 2 or sys.argv[1] not in known_cores:
    raise SystemExit("Pass the exact core name from the build matrix.")
core = sys.argv[1]
src = Path(__file__).resolve().with_name("launch-request.inc")
Path("frontend/drivers/swiss_arcade_launch.inc").write_text(src.read_text())
header = Path("frontend/drivers/swiss_arcade_launch_id.h")
header.write_text(
    f'#define SWISS_ARCADE_CORE_FILE "{core}_libretro_ngc.dol"\n'
    if core in arcade_cores else "/* Non-arcade: no SD launch request. */\n"
)

replace_once(front, "static void base_dir(int argc, char *argv[], char *s, size_t len)", '''#include "swiss_arcade_launch_id.h"
#include "swiss_arcade_launch.inc"

static void base_dir(int argc, char *argv[], char *s, size_t len)''')
replace_once(front, '''   (void)args;

   base_dir(*argc, argv, g_defaults.dirs[DEFAULT_DIR_CORE],
         sizeof(g_defaults.dirs[DEFAULT_DIR_CORE]));
   chdir(g_defaults.dirs[DEFAULT_DIR_CORE]);''', '''   (void)args;

#if defined(HW_DOL) && defined(SWISS_ARCADE_CORE_FILE) && !defined(IS_SALAMANDER)
   const char *swiss_content = swiss_launch_read(*argc, argv);
   if (swiss_content)
   {
      char *slash;
      strlcpy(g_defaults.dirs[DEFAULT_DIR_CORE], swiss_launch_exe,
            sizeof(g_defaults.dirs[DEFAULT_DIR_CORE]));
      slash = strrchr(g_defaults.dirs[DEFAULT_DIR_CORE], '/');
      if (slash)
         *slash = '\\0';
   }
   else
#endif
   base_dir(*argc, argv, g_defaults.dirs[DEFAULT_DIR_CORE],
         sizeof(g_defaults.dirs[DEFAULT_DIR_CORE]));
   chdir(g_defaults.dirs[DEFAULT_DIR_CORE]);''')
replace_once(front, '''   if (*argc <= 0 || !argv)
   {
      if (params)''', '''#if defined(HW_DOL) && defined(SWISS_ARCADE_CORE_FILE)
   if (swiss_content && params)
   {
      params->content_path  = swiss_content;
      params->sram_path     = NULL;
      params->state_path    = NULL;
      params->config_path   = NULL;
      params->libretro_path = NULL;
      params->flags        &= ~(RARCH_MAIN_WRAP_FLAG_NO_CONTENT);
      params->flags        |= RARCH_MAIN_WRAP_FLAG_TOUCHED;
      gk_swiss_arcade_trace("frontend_content", swiss_content, 1);
   }
   else
#endif
   if (*argc <= 0 || !argv)
   {
      if (params)''')
replace_once("tasks/task_content.c", '''   return retroarch_main_init_core(job->wrap_args->argc,
         job->wrap_args->argv, !job->staged, &job->verbosity);''', '''#if defined(GEKKO_NATIVE) && defined(HW_DOL)
   extern void gk_swiss_arcade_trace(const char*, const char*, int);
   int i;
   bool ok;
   gk_swiss_arcade_trace("core_init_argc", NULL, job->wrap_args->argc);
   for (i = 0; i < job->wrap_args->argc; ++i)
      gk_swiss_arcade_trace("core_init_argv", job->wrap_args->argv[i], i);
   ok = retroarch_main_init_core(job->wrap_args->argc,
         job->wrap_args->argv, !job->staged, &job->verbosity);
   gk_swiss_arcade_trace("core_init_result", NULL, ok);
   return ok;
#else
   return retroarch_main_init_core(job->wrap_args->argc,
         job->wrap_args->argv, !job->staged, &job->verbosity);
#endif''')
replace_once("tasks/task_content.c", '''   return retroarch_main_init_drivers(job->staged, job->verbosity);''', '''#if defined(GEKKO_NATIVE) && defined(HW_DOL)
   extern void gk_swiss_arcade_trace(const char*, const char*, int);
   bool ok = retroarch_main_init_drivers(job->staged, job->verbosity);
   gk_swiss_arcade_trace("drivers_init_result", NULL, ok);
   return ok;
#else
   return retroarch_main_init_drivers(job->staged, job->verbosity);
#endif''')
replace_once("runloop.c", '''   CORE_SESSION_CONSOLE_ENTER(runloop_st, 0);
#ifdef HAVE_IMAGEVIEWER
   if (!load_info''', '''#if defined(GEKKO_NATIVE) && defined(HW_DOL)
   extern void gk_swiss_arcade_trace(const char*, const char*, int);
   gk_swiss_arcade_trace("retro_load_game_input",
         load_info ? load_info->first_path : NULL, load_info != NULL);
#endif
   CORE_SESSION_CONSOLE_ENTER(runloop_st, 0);
#ifdef HAVE_IMAGEVIEWER
   if (!load_info''')
replace_once("runloop.c", '''   /* Whatever the core set while loading: its first frame may be some''', '''#if defined(GEKKO_NATIVE) && defined(HW_DOL)
   gk_swiss_arcade_trace("retro_load_game_result", NULL, game_loaded);
#endif

   /* Whatever the core set while loading: its first frame may be some''')
