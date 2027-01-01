#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include "../uint16.h"
#include "../uint32.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when the machine is unknown, coff_check()
   refuses the image or some section's raw data lies outside the file */
int
binfmt_init_coff(binfmt_file* bf, const void* base, size_t size) {
  coff_file_header* fhdr;
  coff_section_header* sections;
  uint16 machine, nsections, i;
  uint32 off, raw;


  byte_zero(bf, sizeof(*bf));

  if(size < sizeof(*fhdr)) {
    errno = EINVAL;
    return -1;
  }
  fhdr = (coff_file_header*)base;

  machine = uint16_get(&fhdr->machine);
  if(machine != COFF_FILE_MACHINE_I386 && machine != COFF_FILE_MACHINE_ARMNT &&
     machine != COFF_FILE_MACHINE_AMD64 && machine != COFF_FILE_MACHINE_ARM64) {
    errno = EINVAL;
    return -1;
  }

  if(coff_check(base, size)) {
    errno = EINVAL;
    return -1;
  }

  nsections = uint16_get(&fhdr->number_of_sections);
  sections = coff_header_sections(base, 0);
  for(i = 0; i < nsections; i++) {
    off = uint32_get(&sections[i].pointer_to_raw_data);
    raw = uint32_get(&sections[i].size_of_raw_data);

    /* BSS (0x80) holds no raw data, the rest must lie in the file */
    if(!(uint32_get(&sections[i].characteristics) & 0x80) &&
       !(off <= size && raw <= size - off)) {
      errno = EINVAL;
      return -1;
    }
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = COFF;
  bf->bits = (machine == COFF_FILE_MACHINE_AMD64 || machine == COFF_FILE_MACHINE_ARM64)
               ? B64 : B32;
  bf->next_field = binfmt_coff_field;
  bf->next_record = binfmt_coff_record;
  bf->next_aux = binfmt_coff_aux;
  bf->next_line = binfmt_coff_line;
  bf->next_section = binfmt_coff_section;
  bf->next_symbol = binfmt_coff_symbol;
  bf->next_needed = 0;
  bf->next_import = 0;
  return 0;
}
