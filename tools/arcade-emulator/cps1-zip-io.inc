/* Read-only native ZIP I/O for CPS-1.
 * Keep at most one small compressed archive in RAM during driver init.
 * Large archives stay on disk behind a small aligned read window.
 * All ZIP offsets are checked and MiniZip never calls stdio fseek/ftell.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#ifdef GEKKO
#include <malloc.h>
#endif

#define SWISS_ZIP_CACHE_LIMIT (2u * 1024u * 1024u)
#define SWISS_ZIP_WINDOW_SIZE (16u * 1024u)
#define SWISS_ZIP_PATH_LIMIT 1024

#ifdef __cplusplus
extern "C" {
#endif
void gk_swiss_arcade_trace(const char*, const char*, int);
#ifdef __cplusplus
}
#endif

static unsigned char *swiss_zip_cached;
static size_t swiss_zip_cached_size;
static unsigned swiss_zip_cached_users;
static char swiss_zip_cached_path[SWISS_ZIP_PATH_LIMIT];

struct swiss_zip_stream
{
   int fd, error, cached;
   size_t size, pos, window_start, window_len;
   unsigned char *window;
};

static unsigned char *swiss_zip_alloc(size_t bytes)
{
#ifdef GEKKO
   return (unsigned char*)memalign(32, bytes);
#else
   return (unsigned char*)malloc(bytes);
#endif
}

/* Caller must have closed its ZIP handle before dropping the cache. */
static void swiss_zip_drop_cache(void)
{
   if (swiss_zip_cached_users)
      return;
   free(swiss_zip_cached);
   swiss_zip_cached = NULL;
   swiss_zip_cached_size = 0;
   swiss_zip_cached_path[0] = '\0';
}

static int swiss_zip_read_exact(int fd, unsigned char *dst, size_t count)
{
   size_t done = 0;
   while (done < count)
   {
      size_t chunk = count - done;
      ssize_t n;
      if (chunk > SWISS_ZIP_WINDOW_SIZE)
         chunk = SWISS_ZIP_WINDOW_SIZE;
      n = read(fd, dst + done, chunk);
      if (n < 0 && errno == EINTR)
         continue;
      if (n <= 0)
         return 0;
      done += (size_t)n;
   }
   return 1;
}

static voidpf ZCALLBACK swiss_zip_open_cb(voidpf opaque, const void *name, int mode)
{
   const char *path = (const char*)name;
   struct swiss_zip_stream *stream;
   struct stat st;
   (void)opaque;
   if (!path || (mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER) != ZLIB_FILEFUNC_MODE_READ)
      return NULL;
   stream = (struct swiss_zip_stream*)calloc(1, sizeof(*stream));
   if (!stream)
      return NULL;
   stream->fd = -1;
   if (swiss_zip_cached && !strcmp(path, swiss_zip_cached_path))
   {
      stream->size = swiss_zip_cached_size;
      stream->cached = 1;
      ++swiss_zip_cached_users;
      return stream;
   }

   gk_swiss_arcade_trace("zip_backend_open", path, 1);
   stream->fd = open(path, O_RDONLY);
   gk_swiss_arcade_trace("zip_backend_fd", path, stream->fd >= 0);
   if (stream->fd < 0)
      goto fail;
   if (fstat(stream->fd, &st) || !S_ISREG(st.st_mode) ||
         st.st_size <= 0 || (uint64_t)st.st_size > INT32_MAX)
      goto fail;
   stream->size = (size_t)st.st_size;
   gk_swiss_arcade_trace("zip_backend_size", path, (int)stream->size);

   if (stream->size <= SWISS_ZIP_CACHE_LIMIT && !swiss_zip_cached_users &&
         strlen(path) < sizeof(swiss_zip_cached_path))
   {
      swiss_zip_drop_cache();
      swiss_zip_cached = swiss_zip_alloc(stream->size);
      if (swiss_zip_cached)
      {
         int ok;
         gk_swiss_arcade_trace("zip_cache_read_enter", path, (int)stream->size);
         ok = swiss_zip_read_exact(stream->fd, swiss_zip_cached, stream->size);
         gk_swiss_arcade_trace("zip_cache_read_result", path, ok);
         if (!ok)
         {
            swiss_zip_drop_cache();
            goto fail;
         }
         close(stream->fd);
         stream->fd = -1;
         stream->cached = 1;
         swiss_zip_cached_size = stream->size;
         strcpy(swiss_zip_cached_path, path);
         ++swiss_zip_cached_users;
         return stream;
      }
   }

   stream->window = swiss_zip_alloc(SWISS_ZIP_WINDOW_SIZE);
   gk_swiss_arcade_trace("zip_window_allocated", path, stream->window != NULL);
   if (!stream->window)
      goto fail;
   return stream;

fail:
   gk_swiss_arcade_trace("zip_backend_open_failed", path, errno);
   if (stream->fd >= 0)
      close(stream->fd);
   free(stream->window);
   free(stream);
   return NULL;
}

static uLong ZCALLBACK swiss_zip_read_cb(voidpf opaque, voidpf handle, void *buf, uLong size)
{
   struct swiss_zip_stream *stream = (struct swiss_zip_stream*)handle;
   unsigned char *dst = (unsigned char*)buf;
   size_t need, done = 0;
   (void)opaque;
   if (!stream || stream->error || stream->pos >= stream->size)
      return 0;
   need = stream->size - stream->pos;
   if ((uint64_t)size < need)
      need = (size_t)size;
   if (stream->cached)
   {
      memcpy(dst, swiss_zip_cached + stream->pos, need);
      stream->pos += need;
      return (uLong)need;
   }
   while (done < need)
   {
      size_t rel, n;
      if (!stream->window_len || stream->pos < stream->window_start ||
            stream->pos - stream->window_start >= stream->window_len)
      {
         stream->window_start = (stream->pos / SWISS_ZIP_WINDOW_SIZE) * SWISS_ZIP_WINDOW_SIZE;
         stream->window_len = stream->size - stream->window_start;
         if (stream->window_len > SWISS_ZIP_WINDOW_SIZE)
            stream->window_len = SWISS_ZIP_WINDOW_SIZE;
         if (lseek(stream->fd, (off_t)stream->window_start, SEEK_SET) != (off_t)stream->window_start ||
               !swiss_zip_read_exact(stream->fd, stream->window, stream->window_len))
         {
            stream->error = 1;
            gk_swiss_arcade_trace("zip_window_read_failed", NULL, (int)stream->window_start);
            break;
         }
      }
      rel = stream->pos - stream->window_start;
      n = stream->window_len - rel;
      if (n > need - done)
         n = need - done;
      memcpy(dst + done, stream->window + rel, n);
      stream->pos += n;
      done += n;
   }
   return (uLong)done;
}

static uLong ZCALLBACK swiss_zip_write_cb(voidpf opaque, voidpf handle, const void *buf, uLong size)
{
   (void)opaque; (void)handle; (void)buf; (void)size;
   return 0;
}

static ZPOS64_T ZCALLBACK swiss_zip_tell_cb(voidpf opaque, voidpf handle)
{
   struct swiss_zip_stream *stream = (struct swiss_zip_stream*)handle;
   (void)opaque;
   return stream ? (ZPOS64_T)stream->pos : (ZPOS64_T)-1;
}

static long ZCALLBACK swiss_zip_seek_cb(voidpf opaque, voidpf handle, ZPOS64_T offset, int origin)
{
   struct swiss_zip_stream *stream = (struct swiss_zip_stream*)handle;
   uint64_t base;
   (void)opaque;
   if (!stream)
      return -1;
   switch (origin)
   {
      case ZLIB_FILEFUNC_SEEK_SET: base = 0; break;
      case ZLIB_FILEFUNC_SEEK_CUR: base = stream->pos; break;
      case ZLIB_FILEFUNC_SEEK_END: base = stream->size; break;
      default: return -1;
   }
   /* MiniZip passes signed relative offsets through its unsigned API.
    * Decode negatives without signed overflow. */
   if (offset > INT64_MAX)
   {
      uint64_t backwards = ~(uint64_t)offset + 1;
      if (origin == ZLIB_FILEFUNC_SEEK_SET || backwards > base)
         return -1;
      stream->pos = (size_t)(base - backwards);
   }
   else
   {
      if ((uint64_t)offset > (uint64_t)stream->size - base)
         return -1;
      stream->pos = (size_t)(base + offset);
   }
   return 0;
}

static int ZCALLBACK swiss_zip_close_cb(voidpf opaque, voidpf handle)
{
   struct swiss_zip_stream *stream = (struct swiss_zip_stream*)handle;
   int result = 0;
   (void)opaque;
   if (!stream)
      return -1;
   if (stream->cached)
      --swiss_zip_cached_users;
   else if (stream->fd >= 0)
      result = close(stream->fd);
   free(stream->window);
   free(stream);
   return result;
}

static int ZCALLBACK swiss_zip_error_cb(voidpf opaque, voidpf handle)
{
   struct swiss_zip_stream *stream = (struct swiss_zip_stream*)handle;
   (void)opaque;
   return stream ? stream->error : 1;
}

static unzFile swiss_zip_open(const char *path)
{
   zlib_filefunc64_def callbacks;
   unzFile zip;
   memset(&callbacks, 0, sizeof(callbacks));
   callbacks.zopen64_file = swiss_zip_open_cb;
   callbacks.zread_file = swiss_zip_read_cb;
   callbacks.zwrite_file = swiss_zip_write_cb;
   callbacks.ztell64_file = swiss_zip_tell_cb;
   callbacks.zseek64_file = swiss_zip_seek_cb;
   callbacks.zclose_file = swiss_zip_close_cb;
   callbacks.zerror_file = swiss_zip_error_cb;
   gk_swiss_arcade_trace("zip_minizip_enter", path, 1);
   zip = unzOpen2_64(path, &callbacks);
   gk_swiss_arcade_trace("zip_minizip_open_result", path, zip != NULL);
   return zip;
}
