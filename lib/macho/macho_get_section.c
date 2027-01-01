#include "../macho.h"
#include "../byte.h"

/* the image has passed macho_check(), fills out with the section at index
   and returns 1, returns 0 past the last */
int
macho_get_section(const void* base, size_t index, macho_section_rec* out) {
  const uint8* x = (const uint8*)base;
  const macho_mach_header* h = (const macho_mach_header*)base;
  size_t off, i, n = 0;
  uint32 j;

  off = macho_header_size(base);

  for(i = 0; i < h->ncmds; i++) {
    const macho_load_command* load = (const macho_load_command*)(x + off);

    if(load->cmd == MACHO_LC_SEGMENT) {
      const macho_segment_command* segment = (const macho_segment_command*)load;
      const macho_section* section = (const macho_section*)(segment + 1);

      for(j = 0; j < segment->nsects; j++, n++) {
        if(n != index)
          continue;

        out->sectname.str = section[j].sectname;
        out->sectname.len = byte_chr(section[j].sectname, 16, 0);
        out->segname.str = section[j].segname;
        out->segname.len = byte_chr(section[j].segname, 16, 0);
        out->addr = section[j].addr;
        out->size = section[j].size;
        out->offset = section[j].offset;
        out->flags = section[j].flags;
        out->initprot = segment->initprot;
        out->align = section[j].align;
        return 1;
      }
    } else if(load->cmd == MACHO_LC_SEGMENT_64) {
      const macho_segment_command_64* segment = (const macho_segment_command_64*)load;
      const macho_section_64* section = (const macho_section_64*)(segment + 1);

      for(j = 0; j < segment->nsects; j++, n++) {
        if(n != index)
          continue;

        out->sectname.str = section[j].sectname;
        out->sectname.len = byte_chr(section[j].sectname, 16, 0);
        out->segname.str = section[j].segname;
        out->segname.len = byte_chr(section[j].segname, 16, 0);
        out->addr = section[j].addr;
        out->size = section[j].size;
        out->offset = section[j].offset;
        out->flags = section[j].flags;
        out->initprot = segment->initprot;
        out->align = section[j].align;
        return 1;
      }
    }

    off += load->cmdsize;
  }

  return 0;
}
