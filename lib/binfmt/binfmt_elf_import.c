#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), reads the undefined, named symbols of
   .dynsym; lib stays empty, the version part after an '@' is cut */
int
binfmt_elf_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
  const uint8* x = bf->baseaddr;
  uint64 shoff, sym_off = 0, sym_sz = 0, str_off = 0, str_sz = 0;
  unsigned shentsize, shnum, link = 0;
  size_t dynsym_idx = (size_t)-1;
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

  if(shoff == 0 || shnum == 0)
    return 0;
  if(shentsize < (bf->bits == B64 ? sizeof(elf64_shdr) : sizeof(elf32_shdr)))
    return 0;
  if(shoff + (uint64)shnum * shentsize > bf->filesize)
    return 0;

  for(i = 0; i < shnum; ++i) {
    const uint8* p = x + shoff + (uint64)i * shentsize;
    uint32 type = bf->bits == B64 ? ((const elf64_shdr*)p)->sh_type : ((const elf32_shdr*)p)->sh_type;
    if(type == ELF_SHT_DYNSYM) {
      dynsym_idx = i;
      break;
    }
  }

  if(dynsym_idx == (size_t)-1)
    return 0;

  {
    const uint8* p = x + shoff + (uint64)dynsym_idx * shentsize;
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

  if(sym_off > bf->filesize || sym_sz > bf->filesize - sym_off)
    return 0;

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

  if(str_off > bf->filesize || str_sz > bf->filesize - str_off)
    return 0;

  entsz = bf->bits == B64 ? sizeof(elf64_sym) : sizeof(elf32_sym);
  num_syms = sym_sz / entsz;

  while(*cursor < num_syms) {
    size_t idx = *cursor;
    const uint8* sym_ptr = x + sym_off + (uint64)idx * entsz;
    uint32 name, shndx;
    uint8 info;

    ++*cursor;

    if(bf->bits == B64) {
      const elf64_sym* sym = (const elf64_sym*)sym_ptr;
      name = sym->st_name;
      info = sym->st_info;
      shndx = sym->st_shndx;
    } else {
      const elf32_sym* sym = (const elf32_sym*)sym_ptr;
      name = sym->st_name;
      info = sym->st_info;
      shndx = sym->st_shndx;
    }

    if(shndx != ELF_SHN_UNDEF || name == 0)
      continue;

    if(ELF_ELF64_ST_TYPE(info) == ELF_STT_SECTION ||
       ELF_ELF64_ST_TYPE(info) == ELF_STT_FILE)
      continue;

    {
      const uint8* s = x + str_off + name;
      size_t l, k;

      if((uint64)name >= str_sz)
        continue;

      l = str_len((const char*)s);
      for(k = 0; k < l; ++k) {
        if(s[k] == '@') {
          l = k;
          break;
        }
      }

      imp->lib.str = "";
      imp->lib.len = 0;
      imp->name.str = (const char*)s;
      imp->name.len = l;
      imp->ordinal = 0;
      return 1;
    }
  }

  return 0;
}
