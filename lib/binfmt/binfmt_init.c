#include "../binfmt.h"
#include "../byte.h"
#include "../uint32.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) for an unknown or damaged image
   Mach-O is known by its magic only and has no section reader */
int
binfmt_init(binfmt_file* bf, const void* base, size_t size) {
  uint32 magic = 0;

  if(!binfmt_init_elf(bf, base, size) || !binfmt_init_pe(bf, base, size) ||
     !binfmt_init_coff(bf, base, size) || !binfmt_init_omf(bf, base, size))
    return 0;

  if(size >= 32)
    byte_copy(&magic, 4, base);

  if(magic != 0xfeedface && magic != 0xfeedfacf) {
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = MACH_O;
  bf->bits = magic == 0xfeedfacf ? B64 : B32;
  bf->next_symbol = 0;
  bf->next_needed = 0;
  bf->next_import = 0;
  bf->next_export = 0;
  return 0;
}
