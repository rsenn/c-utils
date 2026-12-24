#include "../buffer.h"
#include "../byte.h"
#include <errno.h>

#ifndef EINTR
#define EINTR 4
#endif

/* writes out the buffer, 0 when all of it went, -1 when the operation failed.
 * the bytes it did not take stay in the buffer for the next flush */
int
buffer_flush(buffer* b) {
  size_t done = 0, len;
  ssize_t w;

  if(!(len = b->p))
    return 0; /* buffer already empty */

  b->p = 0; /* the operation may look at it */
  errno = 0;

  while(done < len) {
    if((w = b->op(b->fd, b->x + done, len - done, b)) <= 0) {
      if(errno == EINTR)
        continue;

      byte_copy(b->x, len - done, b->x + done);
      b->p = len - done;
      return -1;
    }

    done += (size_t)w;
  }

  return 0;
}
