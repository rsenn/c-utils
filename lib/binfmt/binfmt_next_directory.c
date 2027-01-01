#include "../binfmt.h"
#include <errno.h>

int
binfmt_next_directory(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  if(!bf->next_directory) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_directory(bf, cursor, s);
}
