#include "../elf.h"
#include "../range.h"
#include "../byte.h"

range
elf_dynamic_section(void* elf) {
  range dyn;
  size_t size;
  char* p = elf_get_section(elf, ".dynamic", &size);

  byte_zero(&dyn, sizeof(range));

  if(p) {
    dyn.start = p;
    dyn.end = p + size;
    dyn.elem_size = ELF_BITS(elf) == 64 ? sizeof(elf64_dyn) : sizeof(elf32_dyn);
  }
  return dyn;
}
