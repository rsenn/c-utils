#include "../binfmt.h"
#include "../byte.h"
#include <errno.h>

int
binfmt_next_record(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  if(!bf->next_record) {
    errno = ENOSYS;
    return -1;
  }

  byte_zero(r, sizeof(*r));
  return bf->next_record(bf, cursor, r);
}
