#include "../binfmt.h"
#include "../byte.h"
#include <errno.h>

int
binfmt_next_directory(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  if(!bf->next_directory) {
    errno = ENOSYS;
    return -1;
  }

  /* the readers set only what their format knows */
  byte_zero(s, sizeof(*s));
  return bf->next_directory(bf, cursor, s);
}
