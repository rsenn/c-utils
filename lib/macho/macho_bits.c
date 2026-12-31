#include "../macho.h"
#include "../byte.h"

/* 32 or 64 for a Mach-O image in the byte order of the host, 0 for
   anything else, a fat file and a file of the other byte order included */
int
macho_bits(const void* base) {
  uint32 magic;

  if(base == NULL)
    return 0;

  byte_copy(&magic, sizeof(magic), base);

  if(magic == MACHO_MH_MAGIC)
    return 32;

  if(magic == MACHO_MH_MAGIC_64)
    return 64;

  return 0;
}
