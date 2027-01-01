#include "../binfmt.h"
#include "../byte.h"
#include <errno.h>

int
binfmt_next_segment(const binfmt_file* bf, size_t* cursor, binfmt_segment* s) {
  if(!bf->next_segment) {
    errno = ENOSYS;
    return -1;
  }

  byte_zero(s, sizeof(*s));
  return bf->next_segment(bf, cursor, s);
}
