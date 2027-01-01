#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), unused header entries are skipped */
int
binfmt_elf_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  const uint8* x = bf->baseaddr;
  uint64 shoff, stroff, flags;
  unsigned shentsize, shnum, shstrndx;
  uint32 type, name;

  if(bf->bits == B64) {
    const elf64_ehdr* h = (const elf64_ehdr*)x;

    shoff = h->e_shoff;
    shentsize = h->e_shentsize;
    shnum = h->e_shnum;
    shstrndx = h->e_shstrndx;
  } else {
    const elf32_ehdr* h = (const elf32_ehdr*)x;

    shoff = h->e_shoff;
    shentsize = h->e_shentsize;
    shnum = h->e_shnum;
    shstrndx = h->e_shstrndx;
  }

  while(*cursor < shnum) {
    const uint8* p = x + shoff + (uint64)(*cursor) * shentsize;
    const uint8* strtab = x + shoff + (uint64)shstrndx * shentsize;

    ++*cursor;

    if(bf->bits == B64) {
      const elf64_shdr* sh = (const elf64_shdr*)p;

      type = sh->sh_type;
      name = sh->sh_name;
      flags = sh->sh_flags;
      s->addr = sh->sh_addr;
      s->offset = sh->sh_offset;
      s->size = sh->sh_size;
      stroff = ((const elf64_shdr*)strtab)->sh_offset;
    } else {
      const elf32_shdr* sh = (const elf32_shdr*)p;

      type = sh->sh_type;
      name = sh->sh_name;
      flags = sh->sh_flags;
      s->addr = sh->sh_addr;
      s->offset = sh->sh_offset;
      s->size = sh->sh_size;
      stroff = ((const elf32_shdr*)strtab)->sh_offset;
    }

    if(type == ELF_SHT_NULL)
      continue;

    s->index = *cursor - 1;
    s->name.str = (const char*)x + stroff + name;
    s->name.len = str_len(s->name.str);
    s->filesize = type == ELF_SHT_NOBITS ? 0 : s->size;
    s->flags = type == ELF_SHT_NOBITS ? BINFMT_BSS : 0;
    s->type = type;
    s->rawflags = flags;
    s->align = bf->bits == B64 ? ((const elf64_shdr*)p)->sh_addralign : ((const elf32_shdr*)p)->sh_addralign;

    if(flags & ELF_SHF_ALLOC)
      s->flags |= BINFMT_R;
    if(flags & ELF_SHF_WRITE)
      s->flags |= BINFMT_W;
    if(flags & ELF_SHF_EXECINSTR)
      s->flags |= BINFMT_X;

    return 1;
  }

  return 0;
}
