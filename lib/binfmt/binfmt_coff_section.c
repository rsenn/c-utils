#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include "../uint32.h"

/* the image has passed binfmt_init_coff() */
int
binfmt_coff_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  const uint8* x = bf->baseaddr;
  const coff_file_header* fhdr = (const coff_file_header*)x;
  const coff_section_header* sh;
  uint32 chars;
  uint16 count;

  count = uint16_get(&fhdr->number_of_sections);

  if(*cursor >= count)
    return 0;

  sh = coff_header_sections((const uint8*)x, NULL) + (*cursor)++;
  chars = uint32_get(&sh->characteristics);

  s->name.str = sh->name;
  s->name.len = byte_chr(sh->name, COFF_SECTION_NAME_SIZE, '\0');
  binfmt_coff_name(bf, x, s);
  s->index = *cursor;

  s->addr = uint32_get(&sh->virtual_address);
  s->size = uint32_get(&sh->size_of_raw_data);
  s->offset = uint32_get(&sh->pointer_to_raw_data);
  s->filesize = chars & 0x80 ? 0 : s->size;
  s->flags = 0;
  s->rawflags = chars;
  s->align = chars >> 20 & 0xf ? (uint64)1 << ((chars >> 20 & 0xf) - 1) : 0;

  if(chars & 0x40000000)
    s->flags |= BINFMT_R;
  if(chars & 0x80000000)
    s->flags |= BINFMT_W;
  if(chars & 0x20000000)
    s->flags |= BINFMT_X;
  if(chars & 0x00000080)
    s->flags |= BINFMT_BSS;

  return 1;
}
