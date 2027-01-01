#include "../binfmt.h"
#include "../byte.h"
#include <errno.h>

int
binfmt_next_dynamic(const binfmt_file* bf, size_t* cursor, binfmt_dynamic* s) {
  if(!bf->next_dynamic) {
    errno = ENOSYS;
    return -1;
  }

  byte_zero(s, sizeof(*s));
  return bf->next_dynamic(bf, cursor, s);
}
