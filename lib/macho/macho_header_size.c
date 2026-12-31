#include "../macho.h"

/* the bytes before the first load command, 0 when base is no Mach-O */
size_t
macho_header_size(const void* base) {
  switch(macho_bits(base)) {
    case 64: return sizeof(macho_mach_header_64);
    case 32: return sizeof(macho_mach_header);
  }

  return 0;
}
