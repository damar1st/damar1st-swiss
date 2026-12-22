/* Host integration test against the pinned MiniZip reader and our I/O. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "unzip.h"
#include "cps1-zip-io.inc"

void gk_swiss_arcade_trace(const char* stage, const char* value, int result)
{
   printf("%s=%d%s%s\n", stage, result, value ? " " : "", value ? value : "");
}

static unsigned inspect(const char *path, int expected_cached)
{
   unzFile zip = swiss_zip_open(path);
   unz_global_info gi;
   unsigned n = 0;
   assert(zip);
   assert((swiss_zip_cached != NULL) == expected_cached);
   assert(unzGetGlobalInfo(zip, &gi) == UNZ_OK);
   assert(unzGoToFirstFile(zip) == UNZ_OK);
   do
   {
      unsigned char buf[8192];
      unz_file_info64 info;
      uint64_t total = 0;
      uLong crc = crc32(0, NULL, 0);
      int r;
      assert(unzGetCurrentFileInfo64(zip, &info, NULL, 0, NULL, 0, NULL, 0) == UNZ_OK);
      assert(unzOpenCurrentFile(zip) == UNZ_OK);
      while ((r = unzReadCurrentFile(zip, buf, sizeof(buf))) > 0)
      {
         total += (unsigned)r;
         crc = crc32(crc, buf, (unsigned)r);
      }
      assert(r == 0);
      assert(total == info.uncompressed_size);
      assert(crc == info.crc);
      assert(unzCloseCurrentFile(zip) == UNZ_OK);
      ++n;
   } while (unzGoToNextFile(zip) == UNZ_OK);
   assert(n == gi.number_entry);
   assert(unzClose(zip) == UNZ_OK);
   assert(swiss_zip_cached_users == 0);
   return n;
}

int main(int argc, char **argv)
{
   assert(argc == 4);
   unsigned n = inspect(argv[1], 1);
   assert(inspect(argv[1], 1) == n);
   swiss_zip_drop_cache();
   assert(!swiss_zip_cached);
   assert(inspect(argv[2], 0) > 0);
   assert(!swiss_zip_open(argv[3]));
   swiss_zip_drop_cache();
   assert(!swiss_zip_cached && swiss_zip_cached_users == 0);
   puts("ZIP I/O tests passed");
   return 0;
}
