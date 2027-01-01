#include "../binfmt_internal.h"
#include "../macho.h"

/* the members of the mach header */
int
binfmt_macho_field(const binfmt_file* bf, size_t* cursor, binfmt_field* f) {
  static const binfmt_member header[] = {
      BINFMT_MEMBER(macho_mach_header, magic),
      BINFMT_MEMBER(macho_mach_header, cputype),
      BINFMT_MEMBER(macho_mach_header, cpusubtype),
      BINFMT_MEMBER(macho_mach_header, filetype),
      BINFMT_MEMBER(macho_mach_header, ncmds),
      BINFMT_MEMBER(macho_mach_header, sizeofcmds),
      BINFMT_MEMBER(macho_mach_header, flags),
  };
  size_t i = *cursor;

  if(!binfmt_field_read(bf->baseaddr, header, sizeof(header) / sizeof(*header), "file", &i, f))
    return 0;

  ++*cursor;
  return 1;
}
