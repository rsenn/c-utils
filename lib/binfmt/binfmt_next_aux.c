#include "../binfmt.h"
#include <errno.h>

int
binfmt_next_aux(const binfmt_file* bf, const binfmt_record* r, size_t* cursor, binfmt_field* f) {
  if(!bf->next_aux) {
    errno = ENOSYS;
    return -1;
  }

  return bf->next_aux(bf, r, cursor, f);
}
