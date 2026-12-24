#include <stdlib.h>
#include "../iob_internal.h"

int
iob_addbuf_internal(io_batch* b, const void* buf, uint64 n, void (*cleanup)(struct iob_entry* x)) {
  iob_entry* e;
  if(!n) {
    /* nothing to queue, what was handed over is released right away */
    if(cleanup) {
      iob_entry empty = {FROMBUF, -1, buf, 0, 0, cleanup};
      cleanup(&empty);
    }

    return 1;
  }
  e = array_allocate(&b->b, sizeof(iob_entry), array_length(&b->b, sizeof(iob_entry)));
  if(!e)
    return 0;
  e->type = FROMBUF;
  e->fd = -1;
  e->buf = buf;
  e->n = n;
  e->offset = 0;
  e->cleanup = cleanup;
  b->bytesleft += n;
  ++b->bufs;
  return 1;
}
