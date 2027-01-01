#include "../binfmt_internal.h"
#include "../elf.h"

/* the image has passed elf_check(). Finds .dynsym and its string table, both
   checked against the file size. strsize ends at the last NUL byte, so that
   every name starting below it is terminated. 1 when found, else 0 */
int
binfmt_elf_dynsym(const binfmt_file* bf, binfmt_elf_table* t) {
  const uint8* x = bf->baseaddr;
  uint64 shoff, off, size, stroff, strsize;
  unsigned shentsize, shnum, link, i;
  int is64 = bf->bits == B64;

  if(is64) {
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

  if(!shoff || shentsize < (is64 ? sizeof(elf64_shdr) : sizeof(elf32_shdr)))
    return 0;

  if(shoff > bf->filesize || (uint64)shnum * shentsize > bf->filesize - shoff)
    return 0;

  for(i = 0; i < shnum; i++) {
    const uint8* p = x + shoff + (uint64)i * shentsize;

    if((is64 ? ((const elf64_shdr*)p)->sh_type : ((const elf32_shdr*)p)->sh_type) == ELF_SHT_DYNSYM)
      break;
  }

  if(i == shnum)
    return 0;

  {
    const uint8* p = x + shoff + (uint64)i * shentsize;

    if(is64) {
      const elf64_shdr* sh = (const elf64_shdr*)p;
      off = sh->sh_offset;
      size = sh->sh_size;
      link = sh->sh_link;
    } else {
      const elf32_shdr* sh = (const elf32_shdr*)p;
      off = sh->sh_offset;
      size = sh->sh_size;
      link = sh->sh_link;
    }
  }

  if(link >= shnum || off > bf->filesize || size > bf->filesize - off)
    return 0;

  {
    const uint8* p = x + shoff + (uint64)link * shentsize;

    if(is64) {
      const elf64_shdr* sh = (const elf64_shdr*)p;
      stroff = sh->sh_offset;
      strsize = sh->sh_size;
    } else {
      const elf32_shdr* sh = (const elf32_shdr*)p;
      stroff = sh->sh_offset;
      strsize = sh->sh_size;
    }
  }

  if(stroff > bf->filesize || strsize > bf->filesize - stroff)
    return 0;

  while(strsize && x[stroff + strsize - 1])
    strsize--;

  t->sym = x + off;
  t->entsize = is64 ? sizeof(elf64_sym) : sizeof(elf32_sym);
  t->count = size / t->entsize;
  t->str = (const char*)x + stroff;
  t->strsize = strsize;
  return 1;
}
