#include "../binfmt.h"
#include <errno.h>

/* 1 with *s filled in, 0 at the end, -1 (ENOSYS) without a reader */
int
binfmt_next_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  if(!bf->next_section) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_section(bf, cursor, s);
}
