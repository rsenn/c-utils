#include "../binfmt.h"
#include <errno.h>

/* 1 with *sym filled in, 0 at the end, -1 (ENOSYS) without a reader */
int
binfmt_next_export(const binfmt_file* bf, size_t* cursor, binfmt_symbol* sym) {
  if(!bf->next_export) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_export(bf, cursor, sym);
}
