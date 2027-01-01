#include "../binfmt_internal.h"
#include "../elf.h"
#include "../byte.h"
#include "../str.h"

/* the image has passed elf_check(), reads the undefined, named symbols of
   .dynsym; lib stays empty, the version part after an '@' is cut */
int
binfmt_elf_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
  binfmt_elf_table t;

  if(!binfmt_elf_dynsym(bf, &t))
    return 0;

  while(*cursor < t.count) {
    const uint8* p = t.sym + (*cursor)++ * t.entsize;
    uint32 name;
    unsigned type, shndx;

    if(bf->bits == B64) {
      const elf64_sym* sym = (const elf64_sym*)p;
      name = sym->st_name;
      type = ELF_ELF64_ST_TYPE(sym->st_info);
      shndx = sym->st_shndx;
    } else {
      const elf32_sym* sym = (const elf32_sym*)p;
      name = sym->st_name;
      type = ELF_ELF64_ST_TYPE(sym->st_info);
      shndx = sym->st_shndx;
    }

    if(shndx != ELF_SHN_UNDEF || !name || name >= t.strsize ||
       type == ELF_STT_SECTION || type == ELF_STT_FILE)
      continue;

    imp->lib.str = "";
    imp->lib.len = 0;
    imp->name.str = t.str + name;
    imp->name.len = byte_chr(imp->name.str, str_len(imp->name.str), '@');
    imp->ordinal = 0;
    return 1;
  }

  return 0;
}
