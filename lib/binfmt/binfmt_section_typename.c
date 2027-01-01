#include "../binfmt.h"
#include "../elf.h"

const char*
binfmt_section_typename(const binfmt_file* bf, uint32 type) {
  if(bf->type != ELF)
    return "";

  switch(type) {
    case 0x6ffffff6: return "GNU_HASH";
    case 0x6ffffffd: return "VERDEF";
    case 0x6ffffffe: return "VERNEED";
    case 0x6fffffff: return "VERSYM";
  }

  return type < 18 ? elf_section_typename(type) : "";
}
