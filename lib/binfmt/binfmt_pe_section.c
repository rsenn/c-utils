#include "../binfmt_internal.h"
#include "../byte.h"
#include "../pe.h"
#include "../scan.h"

/* the image has passed pe_check()
   addr includes the image base, a "/123" name is looked up in the COFF
   string table and left as it is when that table does not hold it */
int
binfmt_pe_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  const uint8* x = bf->baseaddr;
  const pe_coff_header* coff = pe_header_coff(bf->baseaddr);
  const uint8* opt = (const uint8*)&coff[1];
  const pe_section_header* sh;
  uint16 count;
  uint32 chars;

  sh = pe_header_sections(bf->baseaddr, &count);

  if(*cursor >= count)
    return 0;

  sh += (*cursor)++;
  chars = sh->characteristics;

  s->name = sh->name;
  s->namelen = byte_chr(sh->name, PE_SECTION_NAME_SIZE, '\0');

  if(s->namelen > 1 && sh->name[0] == '/' && coff->pointer_to_symbol_table) {
    char num[PE_SECTION_NAME_SIZE];
    unsigned long off;
    uint64 pos;

    byte_copy(num, s->namelen - 1, sh->name + 1);
    num[s->namelen - 1] = '\0';

    /* the string table follows the symbols of 18 bytes each */
    if(scan_ulong(num, &off) == s->namelen - 1) {
      pos = (uint64)coff->pointer_to_symbol_table + (uint64)coff->number_of_symbols * 18 + off;

      if(pos < bf->filesize) {
        size_t max = bf->filesize - pos, len = byte_chr((const char*)x + pos, max, '\0');

        if(len < max) {
          s->name = (const char*)x + pos;
          s->namelen = len;
        }
      }
    }
  }

  s->addr = sh->virtual_address;

  if(bf->bits == B64)
    s->addr += ((const pe64_opt_header*)opt)->image_base;
  else
    s->addr += ((const pe32_opt_header*)opt)->image_base;

  s->size = sh->virtual_size ? sh->virtual_size : sh->size_of_raw_data;
  s->offset = sh->pointer_to_raw_data;
  s->filesize = sh->size_of_raw_data < s->size ? sh->size_of_raw_data : s->size;
  s->flags = 0;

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
