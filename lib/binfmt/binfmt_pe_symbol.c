#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"
#include "../str.h"
#include "../uint32.h"
#include "../uint16.h"

/* the image has passed pe_check() */
int
binfmt_pe_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  const pe_coff_header* coff = pe_header_coff(bf->baseaddr);
  const pe_section_header* sections;
  uint16 nsections;
  uint32 scnum;
  int r;

  sections = pe_header_sections(bf->baseaddr, &nsections);
  r = binfmt_coff_walk(bf, coff, sections, nsections, cursor, s, &scnum);
  if(r <= 0)
    return r;

  /* PE: value = image base + VirtualAddress of section scnum + value
   * only when scnum is 1..nsections */
  if(scnum >= 1 && scnum <= (uint32)nsections) {
    const pe_section_header* sec = &sections[scnum - 1];
    uint64 image_base = 0;
    const uint8* opt = (const uint8*)&coff[1];

    if(bf->bits == B64)
      image_base = uint64_get(&((const pe64_opt_header*)opt)->image_base);
    else
      image_base = uint32_get(&((const pe32_opt_header*)opt)->image_base);

    s->value += image_base + uint32_get(&sec->virtual_address);
  }

  return 1;
}
