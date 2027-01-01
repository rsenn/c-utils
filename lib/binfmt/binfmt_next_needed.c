#include "../binfmt.h"
#include <errno.h>

/* 1 with *lib and *len filled in, 0 at the end, -1 (ENOSYS) without a reader */
int
binfmt_next_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  if(!bf->next_needed) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_needed(bf, cursor, lib, len);
}