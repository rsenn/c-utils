#include "../binfmt.h"
#include <errno.h>

int
binfmt_next_field(const binfmt_file* bf, size_t* cursor, binfmt_field* f) {
  if(!bf->next_field) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_field(bf, cursor, f);
}
