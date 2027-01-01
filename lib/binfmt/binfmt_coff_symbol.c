#include "../binfmt_internal.h"

/* the image has passed binfmt_init_coff() */
int
binfmt_coff_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  uint32 scnum;

  return binfmt_coff_walk(bf, cursor, s, &scnum);
}
