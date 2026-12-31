#include "../macho.h"

/* the image has passed macho_check(), 0 at the end */
const macho_load_command*
macho_next_command(const void* base, size_t cmd) {
  const macho_mach_header* h = (const macho_mach_header*)base;
  const uint8* x = (const uint8*)base;
  size_t off, i;

  if(cmd >= h->ncmds)
    return NULL;

  off = macho_header_size(base);

  for(i = 0; i < cmd; i++)
    off += ((const macho_load_command*)(x + off))->cmdsize;

  return (const macho_load_command*)(x + off);
}
