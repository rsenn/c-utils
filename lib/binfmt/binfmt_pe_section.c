#include "../binfmt_internal.h"
#include "../byte.h"
#include "../pe.h"

/* the image has passed pe_check()
   addr includes the image base, a "/123" name is looked up in the COFF
   string table and left as it is when that table does not hold it */
int
binfmt_pe_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  const uint8* x = bf->baseaddr;
  const pe_coff_header* coff = pe_header_coff(bf->baseaddr);
  const uint8* opt = (const uint8*)&coff[1];
  const pe_section_header* sh;
  binfmt_coff_symtab t;
  uint16 count;
  uint32 chars;

  sh = pe_header_sections(bf->baseaddr, &count);

  if(*cursor >= count)
    return 0;

  sh += (*cursor)++;
  chars = sh->characteristics;

  s->name.str = sh->name;
  s->name.len = byte_chr(sh->name, PE_SECTION_NAME_SIZE, '\0');

  binfmt_coff_table(bf, &t);
  binfmt_coff_name(&t, bf, s);
  s->index = *cursor;

  s->addr = sh->virtual_address;

  if(bf->bits == B64)
    s->addr += ((const pe64_opt_header*)opt)->image_base;
  else
    s->addr += ((const pe32_opt_header*)opt)->image_base;

  s->size = sh->virtual_size ? sh->virtual_size : sh->size_of_raw_data;
  s->offset = sh->pointer_to_raw_data;
  s->filesize = sh->size_of_raw_data < s->size ? sh->size_of_raw_data : s->size;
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
