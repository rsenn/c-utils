#include "../binfmt_internal.h"
#include "../elf.h"

/* binfmt_flags of the section with index shndx, 0 for an index that names no
   section inside the file */
unsigned
binfmt_elf_secflags(const binfmt_file* bf, unsigned shndx) {
  const uint8* x = bf->baseaddr;
  uint64 shoff, flags;
  unsigned shentsize, shnum, ret;
  uint32 type;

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

  if(shndx == ELF_SHN_UNDEF || shndx >= shnum || shoff > bf->filesize ||
     (uint64)(shndx + 1) * shentsize > bf->filesize - shoff)
    return 0;

  if(bf->bits == B64) {
    const elf64_shdr* sh = (const elf64_shdr*)(x + shoff + (uint64)shndx * shentsize);
    type = sh->sh_type;
    flags = sh->sh_flags;
  } else {
    const elf32_shdr* sh = (const elf32_shdr*)(x + shoff + (uint64)shndx * shentsize);
    type = sh->sh_type;
    flags = sh->sh_flags;
  }

  ret = type == ELF_SHT_NOBITS ? BINFMT_BSS : 0;

  if(flags & ELF_SHF_ALLOC)
    ret |= BINFMT_R;
  if(flags & ELF_SHF_WRITE)
    ret |= BINFMT_W;
  if(flags & ELF_SHF_EXECINSTR)
    ret |= BINFMT_X;

  return ret;
}
