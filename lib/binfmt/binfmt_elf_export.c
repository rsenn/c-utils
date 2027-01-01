#include "../binfmt_internal.h"
#include "../elf.h"
#include "../str.h"

/* the image has passed elf_check(), reads the defined global and weak
   symbols of .dynsym */
int
binfmt_elf_export(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  binfmt_elf_table t;

  if(!binfmt_elf_dynsym(bf, &t))
    return 0;

  while(*cursor < t.count) {
    const uint8* p = t.sym + (*cursor)++ * t.entsize;
    uint32 name;
    unsigned type, bind, shndx;
    uint64 value, size;

    if(bf->bits == B64) {
      const elf64_sym* sym = (const elf64_sym*)p;
      name = sym->st_name;
      type = ELF_ELF64_ST_TYPE(sym->st_info);
      bind = ELF_ELF64_ST_BIND(sym->st_info);
      shndx = sym->st_shndx;
      value = sym->st_value;
      size = sym->st_size;
    } else {
      const elf32_sym* sym = (const elf32_sym*)p;
      name = sym->st_name;
      type = ELF_ELF64_ST_TYPE(sym->st_info);
      bind = ELF_ELF64_ST_BIND(sym->st_info);
      shndx = sym->st_shndx;
      value = sym->st_value;
      size = sym->st_size;
    }

    if(shndx == ELF_SHN_UNDEF || !name || name >= t.strsize ||
       type == ELF_STT_SECTION || type == ELF_STT_FILE ||
       (bind != ELF_STB_GLOBAL && bind != ELF_STB_WEAK))
      continue;

    s->name.str = t.str + name;
    s->name.len = str_len(s->name.str);
    s->value = value;
    s->size = size;
    s->flags = bind == ELF_STB_WEAK ? BINFMT_WEAK : BINFMT_GLOBAL;

    if(type == ELF_STT_FUNC)
      s->flags |= BINFMT_FUNC;
    if(type == ELF_STT_OBJECT)
      s->flags |= BINFMT_OBJECT;

    s->secflags = binfmt_elf_secflags(bf, shndx);
    /* from 0xff00 on the numbers are reserved: absolute, common */
    s->section = shndx < 0xff00 ? shndx : 0;
    return 1;
  }

  return 0;
}
