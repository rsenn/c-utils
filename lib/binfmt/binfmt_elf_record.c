#include "../binfmt_internal.h"
#include "../byte.h"
#include "../elf.h"

/* every symbol of the symbol tables, .symtab and .dynsym alike. The section
   numbers of the tables are walked in *cursor */
int
binfmt_elf_record(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  static const char* const kinds[] = {"NOTYPE", "OBJECT", "FUNC", "SECTION", "FILE", "COMMON", "TLS"};
  static const char* const binds[] = {"LOCAL", "GLOBAL", "WEAK"};
  const uint8* x = bf->baseaddr;
  unsigned entsize = bf->bits == B64 ? sizeof(elf64_sym) : sizeof(elf32_sym);
  unsigned shentsize = bf->bits == B64 ? sizeof(elf64_shdr) : sizeof(elf32_shdr);
  uint64 shoff = bf->bits == B64 ? ((const elf64_ehdr*)x)->e_shoff : ((const elf32_ehdr*)x)->e_shoff;
  uint64 i = *cursor;
  size_t scur = 0;
  binfmt_section sec;

  while(binfmt_next_section(bf, &scur, &sec) == 1) {
    uint64 count, link, stroff, strsize, name;
    const uint8 *e, *strhdr;
    uint8 info;

    if(sec.type != ELF_SHT_SYMTAB && sec.type != ELF_SHT_DYNSYM)
      continue;

    if(sec.offset > bf->filesize || sec.filesize > bf->filesize - sec.offset)
      continue;

    count = sec.filesize / entsize;

    if(i >= count) {
      i -= count;
      continue;
    }

    e = x + shoff + (uint64)sec.index * shentsize;
    link = bf->bits == B64 ? ((const elf64_shdr*)e)->sh_link : ((const elf32_shdr*)e)->sh_link;
    strhdr = x + shoff + link * shentsize;

    if((uint64)(strhdr - x) + shentsize > bf->filesize)
      return 0;

    stroff = bf->bits == B64 ? ((const elf64_shdr*)strhdr)->sh_offset : ((const elf32_shdr*)strhdr)->sh_offset;
    strsize = bf->bits == B64 ? ((const elf64_shdr*)strhdr)->sh_size : ((const elf32_shdr*)strhdr)->sh_size;

    e = x + sec.offset + i * entsize;

    if(bf->bits == B64) {
      const elf64_sym* s = (const elf64_sym*)e;

      name = s->st_name;
      info = s->st_info;
      r->section = s->st_shndx;
      r->value = s->st_value;
      r->size = s->st_size;
    } else {
      const elf32_sym* s = (const elf32_sym*)e;

      name = s->st_name;
      info = s->st_info;
      r->section = s->st_shndx;
      r->value = s->st_value;
      r->size = s->st_size;
    }

    r->number = i;
    r->offset = (uint64)(e - x);
    r->type = info & 0xf;
    r->kind = r->type < sizeof(kinds) / sizeof(*kinds) ? kinds[r->type] : "";
    r->bind = (info >> 4) < sizeof(binds) / sizeof(*binds) ? binds[info >> 4] : "";
    r->name.str = "";

    if(stroff <= bf->filesize && strsize <= bf->filesize - stroff && name < strsize) {
      r->name.str = (const char*)x + stroff + name;
      r->name.len = byte_chr(r->name.str, (size_t)(strsize - name), '\0');
    }

    ++*cursor;
    return 1;
  }

  return 0;
}
