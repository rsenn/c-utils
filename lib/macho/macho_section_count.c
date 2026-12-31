#include "../macho.h"

/* the image has passed macho_check(), the sections of all the segment
   commands */
size_t
macho_section_count(const void* base) {
  const uint8* x = (const uint8*)base;
  const macho_mach_header* h = (const macho_mach_header*)base;
  size_t off, n = 0, i;

  off = macho_header_size(base);

  for(i = 0; i < h->ncmds; i++) {
    const macho_load_command* load = (const macho_load_command*)(x + off);

    if(load->cmd == MACHO_LC_SEGMENT)
      n += ((const macho_segment_command*)load)->nsects;
    else if(load->cmd == MACHO_LC_SEGMENT_64)
      n += ((const macho_segment_command_64*)load)->nsects;

    off += load->cmdsize;
  }

  return n;
}
