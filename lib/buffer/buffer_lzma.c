#include "../buffer.h"
#include "../alloc.h"
#include "../uint8.h"
#include <errno.h>
#include <stdlib.h>

#if HAVE_LIBLZMA
#ifdef __BORLANDC__
#define _MSC_VER 1500
#endif

#define LZMA_API_STATIC 1
#include <lzma.h>

#ifdef __DMC__
#undef LZMA_VLI_UNKNOWN
#define LZMA_VLI_UNKNOWN 18446744073709551615ull
#endif

#define LZMA_BLOCK_SIZE 1024

typedef struct {
  lzma_stream strm;
  lzma_action a;
  buffer* b;
  char buf[1024];
  unsigned done : 1; /* the decoder saw the end of the stream */
} lzma_ctx;

static ssize_t
buffer_lzmaread_op(fd_type fd, void* data, size_t n, buffer* b) {
  lzma_ctx* ctx = b->cookie;
  lzma_stream* strm = &ctx->strm;
  lzma_ret ret;
  ssize_t r;
  size_t a;

  if(ctx->done)
    return 0;

  strm->next_out = data;
  strm->avail_out = n;

  /* until there is output: 0 would mean the end to the caller */
  for(;;) {
    int eof;

    if((r = buffer_feed(ctx->b)) < 0)
      return r;

    eof = r == 0;
    strm->next_in = (uint8*)buffer_PEEK(ctx->b);
    strm->avail_in = a = eof ? 0 : buffer_LEN(ctx->b);
    ctx->a = eof ? LZMA_FINISH : LZMA_RUN;

    ret = lzma_code(strm, ctx->a);
    buffer_SKIP(ctx->b, a - strm->avail_in);
    r = n - strm->avail_out;

    if(ret == LZMA_STREAM_END) {
      ctx->done = 1;
      break;
    }

    /* at the end of the input LZMA_BUF_ERROR says it was cut short */
    if(ret != LZMA_OK) {
      errno = EINVAL;
      r = -1;
      break;
    }

    if(r)
      break;

    if(eof) {
      errno = EINVAL;
      r = -1;
      break;
    }
  }

#ifdef DEBUG_BUFFER
  buffer_putspad(buffer_2, "buffer_lzmaread_op ", 30);
  buffer_puts(buffer_2, "fd=");
  buffer_putlong(buffer_2, fd);

  buffer_puts(buffer_2, " ret=");
  buffer_puts(buffer_2,
              ((const char* const[]){"LZMA_OK",
                                     "LZMA_STREAM_END",
                                     "LZMA_NO_CHECK",
                                     "LZMA_UNSUPPORTED_CHECK",
                                     "LZMA_GET_CHECK",
                                     "LZMA_MEM_ERROR",
                                     "LZMA_MEMLIMIT_ERROR",
                                     "LZMA_FORMAT_ERROR",
                                     "LZMA_OPTIONS_ERROR",
                                     "LZMA_DATA_ERROR",
                                     "LZMA_BUF_ERROR",
                                     "LZMA_PROG_ERROR"})[ret]);

  buffer_puts(buffer_2, " avail_in=");
  buffer_putlong(buffer_2, a);

  buffer_puts(buffer_2, " consumed=");
  buffer_putlong(buffer_2, a - strm->avail_in);

  buffer_puts(buffer_2, " read=");
  buffer_putlong(buffer_2, r);

  buffer_putnlflush(buffer_2);
#endif

  return r;
}

static ssize_t
buffer_lzmawrite_op(fd_type fd, void* data, size_t n, buffer* b) {
  lzma_ctx* ctx = b->cookie;
  lzma_stream* strm = &ctx->strm;
  lzma_ret ret;
  buffer* other = ctx->b;
  ssize_t r = 0, a = buffer_SPACE(other);

  strm->next_in = data;
  strm->avail_in = n;
  strm->next_out = (uint8*)buffer_PEEK(other);
  strm->avail_out = a;

  ctx->a = LZMA_RUN;

  ret = lzma_code(strm, ctx->a);

  if(strm->avail_in == 0 || ret == LZMA_STREAM_END) {
    if((r = n - strm->avail_in) > 0) {
      a = buffer_SPACE(other) - strm->avail_out;
      other->p += a;
    }
  } else if(ret != LZMA_OK) {
    r = -1;
  }

#ifdef DEBUG_BUFFER
  buffer_putspad(buffer_2, "buffer_lzmawrite_op ", 30);
  buffer_puts(buffer_2, "fd=");
  buffer_putlong(buffer_2, fd);

  buffer_puts(buffer_2, " ret=");
  buffer_puts(buffer_2,
              ((const char* const[]){"LZMA_OK",
                                     "LZMA_STREAM_END",
                                     "LZMA_NO_CHECK",
                                     "LZMA_UNSUPPORTED_CHECK",
                                     "LZMA_GET_CHECK",
                                     "LZMA_MEM_ERROR",
                                     "LZMA_MEMLIMIT_ERROR",
                                     "LZMA_FORMAT_ERROR",
                                     "LZMA_OPTIONS_ERROR",
                                     "LZMA_DATA_ERROR",
                                     "LZMA_BUF_ERROR",
                                     "LZMA_PROG_ERROR"})[ret]);

  buffer_puts(buffer_2, " avail_in=");
  buffer_putlong(buffer_2, n);

  buffer_puts(buffer_2, " written=");
  buffer_putlong(buffer_2, a);

  buffer_puts(buffer_2, " consumed=");
  buffer_putlong(buffer_2, n - strm->avail_in);

  buffer_putnlflush(buffer_2);
#endif

  return r;
}

static void
buffer_lzma_close(buffer* b) {
  lzma_ctx* ctx = b->cookie;
  buffer* other = ctx->b;
  lzma_stream* strm = &ctx->strm;
  lzma_ret ret;

  ctx->a = LZMA_FINISH;

  strm->next_in = (uint8*)buffer_PEEK(b);
  strm->avail_in = buffer_LEN(b);

  /* every round hands the encoder the free room of the output buffer and moves
   * the position on by what it wrote; a full buffer is flushed first. An error
   * or a round without progress ends it, the loop did not end at all then. */
  for(;;) {
    size_t space = buffer_SPACE(other);

    if(space == 0) {
      if(buffer_flush(other) < 0 || (space = buffer_SPACE(other)) == 0)
        break;
    }

    strm->next_out = (uint8*)buffer_PEEK(other);
    strm->avail_out = space;

    ret = lzma_code(strm, ctx->a);

    other->p += space - strm->avail_out;

    if(ret == LZMA_STREAM_END || (ret != LZMA_OK && ret != LZMA_BUF_ERROR))
      break;

    if(strm->avail_out == space)
      break;
  }

  buffer_flush(other);

  b->deinit = 0;
  buffer_close(b);

#ifdef DEBUG_BUFFER
  buffer_putspad(buffer_2, "buffer_lzma_close ", 30);

  buffer_puts(buffer_2, " ret=");
  buffer_puts(buffer_2,
              ((const char* const[]){"LZMA_OK",
                                     "LZMA_STREAM_END",
                                     "LZMA_NO_CHECK",
                                     "LZMA_UNSUPPORTED_CHECK",
                                     "LZMA_GET_CHECK",
                                     "LZMA_MEM_ERROR",
                                     "LZMA_MEMLIMIT_ERROR",
                                     "LZMA_FORMAT_ERROR",
                                     "LZMA_OPTIONS_ERROR",
                                     "LZMA_DATA_ERROR",
                                     "LZMA_BUF_ERROR",
                                     "LZMA_PROG_ERROR"})[ret]);

  buffer_puts(buffer_2, " avail_in=");
  buffer_putlong(buffer_2, (buffer_LEN(b)));

  buffer_puts(buffer_2, " consumed=");
  buffer_putlong(buffer_2, buffer_LEN(b) - strm->avail_in);

  buffer_putnlflush(buffer_2);
#endif
}

int
buffer_lzma(buffer* b, buffer* other, int compress) {
  lzma_ret ret;
  lzma_ctx* ctx;
  lzma_options_lzma opt_lzma2;
  lzma_filter f[3];

  f[0].id = 0x04; // LZMA_FILTER_X86;
  f[0].options = 0;

  f[1].id = 0x21; // LZMA_FILTER_LZMA2;
  f[1].options = &opt_lzma2;

  f[2].id = 0xffffffffffffffff; // LZMA_VLI_UNKNOWN;

  if(lzma_lzma_preset(&opt_lzma2, LZMA_PRESET_DEFAULT))
    return 0;

  if((ctx = alloc_zero(sizeof(lzma_ctx))) == NULL)
    return 0;

  ctx->b = other;

  buffer_init(b, 0, -1, ctx->buf, sizeof(ctx->buf));
  b->cookie = ctx;
  b->deinit = &buffer_lzma_close;

  b->op = (void*)(compress ? &buffer_lzmawrite_op : &buffer_lzmaread_op);

  ret = compress ? lzma_stream_encoder(&ctx->strm, f, LZMA_CHECK_CRC64)
                 : lzma_stream_decoder(&ctx->strm, 0xffffffffffffffff /*LZMA_VLI_UNKNOWN*/, LZMA_CONCATENATED);

  if(ret != LZMA_OK)
    return 0;

  return 1;
}
#endif
