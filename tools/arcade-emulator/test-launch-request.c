/* Host-side regression test for the native Arcade request parser. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define HW_DOL
#define SWISS_ARCADE_CORE_FILE "fbalpha2012_cps1_libretro_ngc.dol"
enum { VOL_COUNT = 2 };
struct volume { const char *name; int mounted; };
static struct volume volumes[VOL_COUNT] = {{"sd", 1}, {"carda", 1}};
#include "launch-request.inc"

#define REQUEST "sd:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE ".launch"
#define SECOND "carda:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE ".launch"
#define TRACE REQUEST ".log"
#define ROM "sd:/games/Arcade/1941.zip"
#define VALID "SWISSBOOT1\nsd:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE "\n" ROM "\n"

static void put(const char *path, const char *content)
{
    FILE *f = fopen(path, "wb");
    assert(f != NULL);
    assert(fputs(content, f) >= 0);
    assert(fclose(f) == 0);
}

static void reset_reader(void)
{
    swiss_launch_attempted = 0;
    swiss_trace_path[0] = '\0';
}

int main(void)
{
    char temp[] = "/tmp/swiss-arcade-request-XXXXXX";
    const char *path;
    char old[4096];
    assert(getcwd(old, sizeof(old)));
    assert(mkdtemp(temp) && chdir(temp) == 0);
    assert(mkdir("sd:", 0700) == 0);
    assert(mkdir("sd:/emulators", 0700) == 0);
    assert(mkdir("sd:/emulators/retroarch", 0700) == 0);
    assert(mkdir("sd:/games", 0700) == 0);
    assert(mkdir("sd:/games/Arcade", 0700) == 0);
    assert(mkdir("carda:", 0700) == 0);
    assert(mkdir("carda:/emulators", 0700) == 0);
    assert(mkdir("carda:/emulators/retroarch", 0700) == 0);
    put(ROM, "synthetic fixture (not a ROM)");

    /* Valid request succeeds with no loader arguments, and gets consumed. */
    put(REQUEST, VALID);
    path = swiss_launch_read(0, NULL);
    assert(path && !strcmp(path, ROM));
    assert(access(REQUEST, F_OK) != 0 && access(TRACE, F_OK) == 0);
    assert(!swiss_launch_read(0, NULL));

    /* Wrong core, wrong volume, missing line terminator and extra text. */
    const char *bad[] = {
        "SWISSBOOT1\nsd:/emulators/retroarch/fbalpha2012_cps2_libretro_ngc.dol\n" ROM "\n",
        "SWISSBOOT1\nsd:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE "\ncarda:/games/1941.zip\n",
        "SWISSBOOT1\nsd:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE "\n" ROM,
        VALID "extra\n",
        "WRONG\nsd:/emulators/retroarch/" SWISS_ARCADE_CORE_FILE "\n" ROM "\n"
    };
    for (unsigned i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i) {
        reset_reader();
        put(REQUEST, bad[i]);
        assert(!swiss_launch_read(0, NULL));
        assert(access(REQUEST, F_OK) != 0);
    }

    /* Missing ROM does not replay; multiple requests refuse to guess. */
    reset_reader();
    assert(unlink(ROM) == 0);
    put(REQUEST, VALID);
    assert(!swiss_launch_read(0, NULL));
    assert(access(REQUEST, F_OK) != 0);
    reset_reader();
    put(REQUEST, VALID);
    put(SECOND, VALID);
    assert(!swiss_launch_read(0, NULL));
    assert(access(REQUEST, F_OK) == 0 && access(SECOND, F_OK) == 0);
    assert(unlink(REQUEST) == 0 && unlink(SECOND) == 0 && unlink(TRACE) == 0);
    assert(!rmdir("sd:/games/Arcade") && !rmdir("sd:/games"));
    assert(!rmdir("sd:/emulators/retroarch") && !rmdir("sd:/emulators") && !rmdir("sd:"));
    assert(!rmdir("carda:/emulators/retroarch") && !rmdir("carda:/emulators") && !rmdir("carda:"));
    assert(!chdir(old) && !rmdir(temp));
    puts("Arcade launch request: no-argv load, one-shot deletion, wrong core/volume, malformed file, missing ROM, ambiguous volumes: OK");
    return 0;
}
