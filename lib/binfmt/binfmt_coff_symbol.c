#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include "../str.h"
#include "../uint32.h"
#include "../uint16.h"

/* the image has passed binfmt_init_coff() */
int
binfmt_coff_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  const coff_file_header* fhdr = (const coff_file_header*)x;
  const coff_section_header* sections;
  uint32 nsections;
  uint32 scnum;

  nsections = uint16_get(&fhdr->number_of_sections);
  sections = coff_header_sections((void*)x, NULL);

  return binfmt_coff_walk(bf, fhdr, sections, nsections, cursor, s, &scnum);
}