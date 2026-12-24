#include "../elf.h"

void*
elf_get_section(void* elf, const char* name, size_t* szp) {
  int si = elf_section_find(elf, name);

  if(si != -1) {
    range sections = elf_section_headers(elf);
    uint32 type = ELF_GET(elf, range_index(&sections, si), shdr, sh_type);

    /* no bytes in the file (.bss, or a file stripped to its debug data) */
    if(!type || type == ELF_SHT_NOBITS)
      si = -1;
  }

  if(si != -1) {
    if(szp)
      *szp = elf_section_size(elf, si);
    return elf_section_offset(elf, si);
  } else {
    if(szp)
      *szp = 0;
  }
  return 0;
}
