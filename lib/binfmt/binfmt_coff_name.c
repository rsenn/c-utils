#include "../binfmt_internal.h"
#include "../byte.h"
#include "../scan.h"

/* rewrite a long section name, "/123" or for Microchip four zero bytes and the
   offset, into the string table of the image, leaving it as it is when the
   table does not hold it */
void
binfmt_coff_name(const binfmt_coff_symtab* t, const binfmt_file* bf, binfmt_section* s) {
  char num[8];
  unsigned long off;
  size_t max, len;

  /* no symbol table, so no string table */
  if(t->symbols == bf->baseaddr)
    return;

  if(t->microchip && !s->name.len) {
    off = (unsigned long)binfmt_le((const uint8*)s->name.str + 4, 4);
  } else {
    if(!(s->name.len > 1 && s->name.str[0] == '/'))
      return;

    byte_copy(num, s->name.len - 1, s->name.str + 1);
    num[s->name.len - 1] = '\0';

    if(scan_ulong(num, &off) != s->name.len - 1)
      return;
  }

  max = bf->filesize - (size_t)((const uint8*)t->strings - bf->baseaddr);

  if(off < max && (len = byte_chr(t->strings + off, max - off, '\0')) < max - off) {
    s->name.str = t->strings + off;
    s->name.len = len;
  }
}
