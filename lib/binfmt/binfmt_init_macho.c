#include "../binfmt_internal.h"
#include "../macho.h"
#include "../byte.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when macho_check() refuses the image. Only the
   byte order of the host, no fat files */
int
binfmt_init_macho(binfmt_file* bf, const void* base, size_t size) {
  byte_zero(bf, sizeof(*bf));

  if(macho_check(base, size)) {
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = MACH_O;
  bf->bits = macho_bits(base) == 64 ? B64 : B32;
  bf->next_field = binfmt_macho_field;
  bf->next_segment = binfmt_macho_segment;
  bf->next_record = binfmt_macho_record;
  bf->next_section = binfmt_macho_section;
  bf->next_symbol = binfmt_macho_symbol;
  bf->next_needed = binfmt_macho_needed;
  bf->next_import = binfmt_macho_import;
  bf->next_export = binfmt_macho_export;
  return 0;
}
