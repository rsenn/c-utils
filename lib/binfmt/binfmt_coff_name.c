#include "../binfmt.h"
#include "../coff.h"
#include "../byte.h"
#include "../scan.h"
#include "../uint32.h"

/* rewrite a "/123" section name into the string table of the image,
   leaving it as it is when the table does not hold it */
void
binfmt_coff_name(const binfmt_file* bf, const uint8* coffhdr, binfmt_section* s) {
  const coff_file_header* ch = (const coff_file_header*)coffhdr;
  char num[COFF_SECTION_NAME_SIZE];
  unsigned long off;
  uint64 pos;
  size_t max, len;

  if(!(s->name.len > 1 && s->name.str[0] == '/'))
    return;

  if(uint32_get(&ch->pointer_to_symbol_table) == 0)
    return;

  byte_copy(num, s->name.len - 1, s->name.str + 1);
  num[s->name.len - 1] = '\0';

  /* the string table follows the symbols of 18 bytes each */
  if(scan_ulong(num, &off) == s->name.len - 1) {
    pos = (uint64)uint32_get(&ch->pointer_to_symbol_table) +
          (uint64)uint32_get(&ch->number_of_symbols) * 18 + off;

    if(pos < bf->filesize) {
      max = bf->filesize - pos;
      len = byte_chr((const char*)bf->baseaddr + pos, max, '\0');

      if(len < max) {
        s->name.str = (const char*)bf->baseaddr + pos;
        s->name.len = len;
      }
    }
  }
}
