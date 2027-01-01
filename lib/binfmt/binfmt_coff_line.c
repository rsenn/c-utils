#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"

/* the line number entries of all sections, *cursor counts them */
int
binfmt_coff_line(const binfmt_file* bf, size_t* cursor, binfmt_line* l) {
  binfmt_coff_symtab t;
  const uint8 *x = bf->baseaddr, *sh;
  uint64 i = *cursor;
  unsigned size;
  uint32 n;

  binfmt_coff_table(bf, &t);
  size = t.microchip ? COFF_LINE_SIZE_MICROCHIP : COFF_LINE_SIZE;

  for(n = 0, sh = t.sections; n < t.nsections; n++, sh += 40) {
    uint32 count, chars;
    uint64 table, raw;
    const uint8* e;

    if((uint64)(sh - x) + 40 > bf->filesize)
      return 0;

    raw = binfmt_le(sh + 20, 4);
    table = binfmt_le(sh + 28, 4);
    count = (uint32)binfmt_le(sh + 34, 2);
    chars = (uint32)binfmt_le(sh + 36, 4);

    if(!table || table > bf->filesize || count > (bf->filesize - table) / size)
      continue;

    if(i >= count) {
      i -= count;
      continue;
    }

    e = x + table + i * size;
    l->section = n + 1;
    l->line = (unsigned)binfmt_le(e + 4, 2);
    l->name.str = "";
    l->name.len = 0;
    l->addr = 0;
    l->offset = 0;

    if(t.microchip) {
      unsigned shift = binfmt_coff_shift(&t, chars);
      uint64 sym = binfmt_le(e, 4);

      l->addr = binfmt_le(e + 6, 4) << shift;
      l->offset = raw + (l->addr - (binfmt_le(sh + 12, 4) << shift));

      /* the .file symbol, its auxiliary entry holds the name */
      if(sym + 1 < t.count) {
        const uint8* aux = t.symbols + (sym + 1) * t.entsize;
        uint32 off = (uint32)binfmt_le(aux, 4);

        if(off < t.strsize) {
          l->name.str = t.strings + off;
          l->name.len = byte_chr(l->name.str, t.strsize - off, '\0');
        }
      }
    } else if(l->line) {
      l->addr = binfmt_le(e, 4);
      l->offset = l->addr + raw;
    } else {
      uint64 sym = binfmt_le(e, 4);

      if(sym < t.count)
        binfmt_coff_entryname(&t, t.symbols + sym * t.entsize, &l->name);
    }

    ++*cursor;
    return 1;
  }

  return 0;
}
