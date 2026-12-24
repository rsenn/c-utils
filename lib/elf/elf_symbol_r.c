#include "../elf.h"

/* the bytes of a symbol in the image: empty when it has none there, because it
 * is undefined, absolute or common, lies in .bss, or has no size */
range
elf_symbol_r(void* elf, void* sym) {
  range r, sections = elf_section_headers(elf);
  unsigned shndx = ELF_GET(elf, sym, sym, st_shndx);
  uint64 size = ELF_GET(elf, sym, sym, st_size), off;
  void* shdr;

  r.start = r.end = 0;
  r.elem_size = 1;

  if(shndx == 0 || shndx >= ELF_GET(elf, elf, ehdr, e_shnum))
    return r;

  shdr = range_index(&sections, shndx);

  /* elf_check() does not look where these two point */
  if(!ELF_GET(elf, shdr, shdr, sh_type) || ELF_GET(elf, shdr, shdr, sh_type) == ELF_SHT_NOBITS)
    return r;

  /* st_value is an address in the section; sh_addr is 0 in object files */
  off = ELF_GET(elf, sym, sym, st_value) - ELF_GET(elf, shdr, shdr, sh_addr);

  if(off > ELF_GET(elf, shdr, shdr, sh_size) || size > ELF_GET(elf, shdr, shdr, sh_size) - off)
    return r;

  r.start = (char*)elf + ELF_GET(elf, shdr, shdr, sh_offset) + off;
  r.end = r.start + size;
  r.elem_size = size;
  return r;
}
