#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), a program header table that does not lie
   in the file has no segments */
int
binfmt_elf_segment(const binfmt_file* bf, size_t* cursor, binfmt_segment* s) {
  static const char* const types[] = {"NULL", "LOAD", "DYNAMIC", "INTERP", "NOTE", "SHLIB", "PHDR", "TLS"};
  const uint8* x = bf->baseaddr;
  uint64 phoff, size;
  unsigned phnum, flags;
  const char* name = "";
  uint32 type;

  if(bf->bits == B64) {
    const elf64_ehdr* h = (const elf64_ehdr*)x;

    phoff = h->e_phoff;
    phnum = h->e_phentsize == sizeof(elf64_phdr) ? h->e_phnum : 0;
    size = sizeof(elf64_phdr);
  } else {
    const elf32_ehdr* h = (const elf32_ehdr*)x;

    phoff = h->e_phoff;
    phnum = h->e_phentsize == sizeof(elf32_phdr) ? h->e_phnum : 0;
    size = sizeof(elf32_phdr);
  }

  if(*cursor >= phnum || phoff > bf->filesize || phnum * size > bf->filesize - phoff)
    return 0;

  if(bf->bits == B64) {
    const elf64_phdr* p = (const elf64_phdr*)(x + phoff) + *cursor;

    type = p->p_type;
    flags = p->p_flags;
    s->offset = p->p_offset;
    s->filesize = p->p_filesz;
    s->addr = p->p_vaddr;
    s->memsize = p->p_memsz;
    s->paddr = p->p_paddr;
  } else {
    const elf32_phdr* p = (const elf32_phdr*)(x + phoff) + *cursor;

    type = p->p_type;
    flags = p->p_flags;
    s->offset = p->p_offset;
    s->filesize = p->p_filesz;
    s->addr = p->p_vaddr;
    s->memsize = p->p_memsz;
    s->paddr = p->p_paddr;
  }

  if(type < sizeof(types) / sizeof(*types))
    name = types[type];
  else if(type == ELF_PT_GNU_EH_FRAME)
    name = "GNU_EH_FRAME";
  else if(type == 0x6474e551)
    name = "GNU_STACK";
  else if(type == 0x6474e552)
    name = "GNU_RELRO";
  else if(type == 0x6474e553)
    name = "GNU_PROPERTY";

  s->name.str = name;
  s->name.len = str_len(name);

  /* PF_X is 1, PF_W 2 and PF_R 4 as in binfmt_flags */
  s->flags = flags & (BINFMT_R | BINFMT_W | BINFMT_X);
  ++*cursor;
  return 1;
}
