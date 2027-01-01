#include "../binfmt.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) for an unknown or damaged image */
int
binfmt_init(binfmt_file* bf, const void* base, size_t size) {
  if(!binfmt_init_elf(bf, base, size) || !binfmt_init_pe(bf, base, size) ||
     !binfmt_init_coff(bf, base, size) || !binfmt_init_omf(bf, base, size) ||
     !binfmt_init_macho(bf, base, size))
    return 0;

  errno = EINVAL;
  return -1;
}
