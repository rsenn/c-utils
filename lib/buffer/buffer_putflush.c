#include "../windoze.h"
#include "../buffer.h"
#include "../byte.h"
#include "../io_internal.h"

#if !WINDOWS_NATIVE
#include <unistd.h>
#include <sys/uio.h>
#endif

#include <errno.h>

#ifndef EINTR
#define EINTR 4
#endif

#ifdef __dietlibc__
#undef __unlikely
#endif

#ifndef __unlikely
#define __unlikely(x) (x)
#endif


ssize_t
buffer_putflush(buffer* b, const char* x, size_t n) {
  /* Since we know we are going to flush anyway, let's see if we can
   * optimize a bit */

  if(!b->p) /* if the buffer is empty, just call buffer_stubborn directly
             */
    return buffer_stubborn(b->op, b->fd, x, n, b);
#if !defined(_DEBUG) && !WINDOWS_NATIVE && defined(HAVE_WRITEV)
  if(b->op == (buffer_op_proto*)&write) {
    struct iovec v[2];
    ssize_t w;
    size_t cl = b->p + n;

    v[0].iov_base = b->x;
    v[0].iov_len = b->p;
    v[1].iov_base = (char*)x;
    v[1].iov_len = n;

    while((w = writev(b->fd, v, 2)) < 0) {
      if(errno == EINTR)
        continue;

      return -1;
    }

    if(__unlikely((size_t)w != cl)) {
      /* partial write: drop what went out, so it is not sent twice */
      if((size_t)w < b->p) {
        byte_copy(b->x, b->p - w, b->x + w);
        b->p -= w;

        if(buffer_flush(b))
          return -1;

        w = 0;
      } else {
        w -= b->p;
        b->p = 0;
      }

      return buffer_stubborn(b->op, b->fd, x + w, n - w, b);
    }

    b->p = 0;
    return 0;
  }
#endif

  if(buffer_put(b, x, n) < 0)
    return -1;

  if(buffer_flush(b) < 0)
    return -1;

  return 0;
}
