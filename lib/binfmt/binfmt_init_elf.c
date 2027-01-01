#include "../binfmt.h"
#include "../binfmt_internal.h"
#include "../byte.h"
#include "../elf.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when elf_check() refuses the image */
int
binfmt_init_elf(binfmt_file* bf, const void* base, size_t size) {
  byte_zero(bf, sizeof(*bf));

  if(elf_check(base, size)) {
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = ELF;
  bf->bits = bf->baseaddr[ELF_EI_CLASS] == ELF_ELFCLASS64 ? B64 : B32;
  bf->next_field = binfmt_elf_field;
  bf->next_segment = binfmt_elf_segment;
  bf->next_dynamic = binfmt_elf_dynamic;
  bf->next_record = binfmt_elf_record;
  bf->next_section = binfmt_elf_section;
  bf->next_symbol = binfmt_elf_symbol;
  bf->next_needed = binfmt_elf_needed;
  bf->next_import = binfmt_elf_import;
  bf->next_export = binfmt_elf_export;
  return 0;
}
