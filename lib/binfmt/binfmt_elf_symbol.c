#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), unused header entries are skipped */
int
binfmt_elf_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  uint64 shoff, sym_off = 0, sym_sz = 0, str_off = 0, str_sz = 0;
  unsigned shentsize, shnum, link = 0;
  size_t symtab_idx = (size_t)-1, dynsym_idx = (size_t)-1, target_idx;
  size_t entsz, num_syms, i;

  if(bf->bits == B64) {
    const elf64_ehdr* h = (const elf64_ehdr*)x;
    shoff = h->e_shoff;
    shentsize = h->e_shentsize;
    shnum = h->e_shnum;
  } else {
    const elf32_ehdr* h = (const elf32_ehdr*)x;
    shoff = h->e_shoff;
    shentsize = h->e_shentsize;
    shnum = h->e_shnum;
  }

  for(i = 0; i < shnum; ++i) {
    const uint8* p = x + shoff + (uint64)i * shentsize;
    uint32 type = bf->bits == B64 ? ((const elf64_shdr*)p)->sh_type : ((const elf32_shdr*)p)->sh_type;
    if(type == ELF_SHT_SYMTAB) {
      symtab_idx = i;
      break;
    }
    if(type == ELF_SHT_DYNSYM && dynsym_idx == (size_t)-1)
      dynsym_idx = i;
  }

  target_idx = symtab_idx != (size_t)-1 ? symtab_idx : dynsym_idx;
  if(target_idx == (size_t)-1)
    return 0;

  {
    const uint8* p = x + shoff + (uint64)target_idx * shentsize;
    if(bf->bits == B64) {
      const elf64_shdr* sh = (const elf64_shdr*)p;
      sym_off = sh->sh_offset;
      sym_sz = sh->sh_size;
      link = sh->sh_link;
    } else {
      const elf32_shdr* sh = (const elf32_shdr*)p;
      sym_off = sh->sh_offset;
      sym_sz = sh->sh_size;
      link = sh->sh_link;
    }
  }

  if(link < shnum) {
    const uint8* p = x + shoff + (uint64)link * shentsize;
    if(bf->bits == B64) {
      const elf64_shdr* sh = (const elf64_shdr*)p;
      str_off = sh->sh_offset;
      str_sz = sh->sh_size;
    } else {
      const elf32_shdr* sh = (const elf32_shdr*)p;
      str_off = sh->sh_offset;
      str_sz = sh->sh_size;
    }
  }

  entsz = bf->bits == B64 ? sizeof(elf64_sym) : sizeof(elf32_sym);
  num_syms = sym_sz / entsz;

  if(*cursor == 0)
    *cursor = 1;

  while(*cursor < num_syms) {
    size_t idx = *cursor;
    const uint8* sym_ptr = x + sym_off + (uint64)idx * entsz;
    uint32 name;
    uint8 info;
    uint16 shndx;
    uint64 val, sz;
    unsigned type, bind;

    ++*cursor;

    if(bf->bits == B64) {
      const elf64_sym* sym = (const elf64_sym*)sym_ptr;
      name = sym->st_name;
      info = sym->st_info;
      shndx = sym->st_shndx;
      val = sym->st_value;
      sz = sym->st_size;
    } else {
      const elf32_sym* sym = (const elf32_sym*)sym_ptr;
      name = sym->st_name;
      info = sym->st_info;
      shndx = sym->st_shndx;
      val = sym->st_value;
      sz = sym->st_size;
    }

    type = ELF_ELF64_ST_TYPE(info);
    bind = ELF_ELF64_ST_BIND(info);

    if(type == ELF_STT_SECTION || type == ELF_STT_FILE)
      continue;

    if((uint64)name >= str_sz)
      continue;

    s->name.str = (const char*)x + str_off + name;
    s->name.len = str_len(s->name.str);
    s->value = val;
    s->size = sz;

    s->flags = 0;
    if(bind == ELF_STB_GLOBAL)
      s->flags |= BINFMT_GLOBAL;
    if(bind == ELF_STB_WEAK)
      s->flags |= BINFMT_WEAK;
    if(shndx == ELF_SHN_UNDEF)
      s->flags |= BINFMT_UNDEF;
    if(type == ELF_STT_FUNC)
      s->flags |= BINFMT_FUNC;
    if(type == ELF_STT_OBJECT)
      s->flags |= BINFMT_OBJECT;

    s->secflags = 0;
    if(shndx < shnum && shndx != ELF_SHN_UNDEF) {
      const uint8* p = x + shoff + (uint64)shndx * shentsize;
      uint32 stype;
      uint64 sflags;
      if(bf->bits == B64) {
        const elf64_shdr* sh = (const elf64_shdr*)p;
        stype = sh->sh_type;
        sflags = sh->sh_flags;
      } else {
        const elf32_shdr* sh = (const elf32_shdr*)p;
        stype = sh->sh_type;
        sflags = sh->sh_flags;
      }
      s->secflags = stype == ELF_SHT_NOBITS ? BINFMT_BSS : 0;
      if(sflags & ELF_SHF_ALLOC)
        s->secflags |= BINFMT_R;
      if(sflags & ELF_SHF_WRITE)
        s->secflags |= BINFMT_W;
      if(sflags & ELF_SHF_EXECINSTR)
        s->secflags |= BINFMT_X;
    }

    return 1;
  }

  return 0;
}
