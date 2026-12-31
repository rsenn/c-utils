#include "../binfmt.h"
#include <errno.h>

/* 1 with *s filled in, 0 at the end, -1 (ENOSYS) without a reader */
int
binfmt_next_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  if(!bf->next_symbol) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_symbol(bf, cursor, s);
}
