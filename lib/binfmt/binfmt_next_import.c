#include "../binfmt.h"
#include <errno.h>

/* 1 with *imp filled in, 0 at the end, -1 (ENOSYS) without a reader */
int
binfmt_next_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
  if(!bf->next_import) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_import(bf, cursor, imp);
}
