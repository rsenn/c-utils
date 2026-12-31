#include "../macho.h"
#include "../byte.h"

/* the bytes at off and len lie inside size */
static int
within(uint64 off, uint64 len, size_t size) {
  return off <= size && len <= size - off;
}

/* a section type that takes no bytes in the file */
static int
is_zerofill(uint32 flags) {
  uint32 type = flags & MACHO_SECTION_TYPE;

  return type == MACHO_S_ZEROFILL || type == MACHO_S_GB_ZEROFILL ||
         type == MACHO_S_THREAD_LOCAL_ZEROFILL;
}

/* a load command that names a dylib in the string table */
static int
is_dylib(const macho_load_command* load) {
  return load->cmd == MACHO_LC_LOAD_DYLIB || load->cmd == MACHO_LC_ID_DYLIB ||
         load->cmd == MACHO_LC_LOAD_WEAK_DYLIB || load->cmd == MACHO_LC_REEXPORT_DYLIB ||
         load->cmd == MACHO_LC_LAZY_LOAD_WEAK_DYLIB || load->cmd == MACHO_LC_UPWARD_DYLIB;
}

/* the image is a Mach-O file in the byte order of the host and the header,
   every load command, the section tables of LC_SEGMENT and LC_SEGMENT_64,
   the data of non zerofill sections, the symbol table, the string table,
   every symbol name and every dylib name lie inside it; returns 0 when so,
   else a text that says what is wrong */
const char*
macho_check(const void* base, size_t size) {
  const uint8* x = (const uint8*)base;
  const macho_mach_header* h;
  size_t hdr, off, i;
  int bits;

  if(base == NULL || size < sizeof(macho_mach_header) || !(bits = macho_bits(base)))
    return "not a Mach-O file";

  if(size < (hdr = macho_header_size(base)))
    return "the header is truncated";

  h = (const macho_mach_header*)x;

  if(h->sizeofcmds > size - hdr)
    return "the load commands are outside the file";

  off = hdr;

  for(i = 0; i < h->ncmds; i++) {
    const macho_load_command* load = (const macho_load_command*)(x + off);

    if(size - off < sizeof(*load) || load->cmdsize < sizeof(*load))
      return "a load command is truncated";

    if(load->cmdsize > size - off || off + load->cmdsize > hdr + h->sizeofcmds)
      return "a load command is outside the file";

    if(load->cmd == MACHO_LC_SEGMENT) {
      const macho_segment_command* segment = (const macho_segment_command*)load;
      const macho_section* section = (const macho_section*)(segment + 1);
      uint32 j;

      if(load->cmdsize < sizeof(*segment))
        return "a segment command is truncated";

      if(segment->nsects > (load->cmdsize - sizeof(*segment)) / sizeof(*section))
        return "the sections do not fit in their segment";

      for(j = 0; j < segment->nsects; j++) {
        if(!is_zerofill(section[j].flags) &&
           !within(section[j].offset, section[j].size, size))
          return "a section is outside the file";
      }
    } else if(load->cmd == MACHO_LC_SEGMENT_64) {
      const macho_segment_command_64* segment = (const macho_segment_command_64*)load;
      const macho_section_64* section = (const macho_section_64*)(segment + 1);
      uint32 j;

      if(load->cmdsize < sizeof(*segment))
        return "a segment command is truncated";

      if(segment->nsects > (load->cmdsize - sizeof(*segment)) / sizeof(*section))
        return "the sections do not fit in their segment";

      for(j = 0; j < segment->nsects; j++) {
        if(!is_zerofill(section[j].flags) &&
           !within(section[j].offset, section[j].size, size))
          return "a section is outside the file";
      }
    } else if(load->cmd == MACHO_LC_SYMTAB) {
      const macho_symtab_command* table = (const macho_symtab_command*)load;
      const uint8* symbol;
      uint32 entsize, j;

      if(load->cmdsize < sizeof(*table))
        return "a symbol table command is truncated";

      entsize = bits == 64 ? sizeof(macho_nlist_64) : sizeof(macho_nlist);

      if(!within(table->symoff, (uint64)table->nsyms * entsize, size))
        return "the symbol table is outside the file";

      if(!within(table->stroff, table->strsize, size))
        return "the string table is outside the file";

      if(table->strsize && x[table->stroff + table->strsize - 1])
        return "the string table is not terminated";

      symbol = x + table->symoff;

      for(j = 0; j < table->nsyms; j++) {
        /* n_strx comes first in both entry layouts */
        uint32 n = ((const macho_nlist*)symbol)->n_strx;

        if(n >= table->strsize)
          return "a symbol name is outside the string table";

        symbol += entsize;
      }
    } else if(is_dylib(load)) {
      const macho_dylib_command* dylib = (const macho_dylib_command*)load;
      uint32 nameoff;

      if(load->cmdsize < sizeof(macho_dylib_command))
        return "a dylib command is truncated";

      nameoff = dylib->dylib.name.offset;

      if(nameoff < sizeof(macho_dylib_command) || nameoff >= load->cmdsize)
        return "a dylib name is outside the load command";

      if(byte_chr((const char*)load + nameoff, load->cmdsize - nameoff, '\0') == load->cmdsize - nameoff)
        return "a dylib name is not terminated";
    }

    off += load->cmdsize;
  }

  return 0;
}
