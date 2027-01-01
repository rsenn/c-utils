#include "../binfmt.h"
#include "../byte.h"
#include <errno.h>

int
binfmt_next_line(const binfmt_file* bf, size_t* cursor, binfmt_line* r) {
  if(!bf->next_line) {
    errno = ENOSYS;
    return -1;
  }

  byte_zero(r, sizeof(*r));
  return bf->next_line(bf, cursor, r);
}
