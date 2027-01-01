#include "../binfmt_internal.h"
#include "../elf.h"

#define IDENT(name, at) \
  { name, at, 1 }

#define EHDR(type) \
  { \
    BINFMT_MEMBER(type, e_type), BINFMT_MEMBER(type, e_machine), \
        BINFMT_MEMBER(type, e_version), BINFMT_MEMBER(type, e_entry), \
        BINFMT_MEMBER(type, e_phoff), BINFMT_MEMBER(type, e_shoff), \
        BINFMT_MEMBER(type, e_flags), BINFMT_MEMBER(type, e_ehsize), \
        BINFMT_MEMBER(type, e_phentsize), BINFMT_MEMBER(type, e_phnum), \
        BINFMT_MEMBER(type, e_shentsize), BINFMT_MEMBER(type, e_shnum), \
        BINFMT_MEMBER(type, e_shstrndx) \
  }

/* the bytes of e_ident, then the members of the header */
int
binfmt_elf_field(const binfmt_file* bf, size_t* cursor, binfmt_field* f) {
  static const binfmt_member ident[] = {
      IDENT("ei_class", ELF_EI_CLASS), IDENT("ei_data", ELF_EI_DATA),
      IDENT("ei_version", ELF_EI_VERSION), IDENT("ei_osabi", ELF_EI_OSABI),
      IDENT("ei_abiversion", ELF_EI_ABIVERSION),
  };
  static const binfmt_member h32[] = EHDR(elf32_ehdr), h64[] = EHDR(elf64_ehdr);
  size_t i = *cursor;

  if(!binfmt_field_read(bf->baseaddr, ident, sizeof(ident) / sizeof(*ident), "file", &i, f) &&
     !binfmt_field_read(bf->baseaddr, bf->bits == B64 ? h64 : h32,
                        sizeof(h32) / sizeof(*h32), "file", &i, f))
    return 0;

  ++*cursor;
  return 1;
}
