#include "../binfmt.h"
#include "../mmap.h"
#include "../byte.h"
#include "../elf.h"
#include "../pe.h"
#include <errno.h>

/* maps filename and tells its format by the content. 0 on success, -1 when it
   cannot be mapped or is no intact ELF, PE or Mach-O image (errno EINVAL).
   sections stays empty for Mach-O, imports and exports are not filled in */
int
binfmt_open(binfmt_file* bf, const char* filename) {
  uint8* x;
  size_t n;
  uint32 magic = 0;

  byte_zero(bf, sizeof(binfmt_file));

  if(!(x = (uint8*)mmap_private(filename, &n)))
    return -1;

  if(n >= 32)
    byte_copy(&magic, 4, x);

  if(!elf_check(x, n)) {
    bf->type = ELF;

    if(x[ELF_EI_CLASS] == ELF_ELFCLASS64) {
      const elf64_ehdr* h = (const elf64_ehdr*)x;

      bf->bits = B64;
      range_init(&bf->sections, elf_header_sections(x), h->e_shnum, h->e_shentsize);
    } else {
      const elf32_ehdr* h = (const elf32_ehdr*)x;

      bf->bits = B32;
      range_init(&bf->sections, elf_header_sections(x), h->e_shnum, h->e_shentsize);
    }

  } else if(!pe_check(x, n)) {
    uint16 count;
    pe_section_header* sections = pe_header_sections(x, &count);
    const uint8* opt = (const uint8*)&pe_header_coff(x)[1];

    bf->type = PE;
    bf->bits = (opt[0] | opt[1] << 8) == PE_MAGIC_PE64 ? B64 : B32;
    range_init(&bf->sections, sections, count, sizeof(pe_section_header));

  } else if(magic == 0xfeedface || magic == 0xfeedfacf) {
    bf->type = MACH_O;
    bf->bits = magic == 0xfeedfacf ? B64 : B32;

  } else {
    mmap_unmap((const char*)x, n);
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = x;
  bf->filesize = n;
  return 0;
}
