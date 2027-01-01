#include "../binfmt_internal.h"

/* the line number entries of all sections, *cursor counts them */
int
binfmt_coff_line(const binfmt_file* bf, size_t* cursor, binfmt_line* l) {
  binfmt_coff_symtab t;
  const uint8 *x = bf->baseaddr, *sh;
  uint64 i = *cursor;
  unsigned nsections, n;
  int have;

  have = binfmt_coff_table(bf, &t);
  nsections = (unsigned)binfmt_le(t.fhdr + 2, 2);

  /* the section headers follow the optional header */
  sh = t.fhdr + 20 + binfmt_le(t.fhdr + 16, 2);

  for(n = 0; n < nsections; n++, sh += 40) {
    unsigned count;
    uint64 table, raw;
    const uint8* e;

    if((uint64)(sh - x) + 40 > bf->filesize)
      return 0;

    raw = binfmt_le(sh + 20, 4);
    table = binfmt_le(sh + 28, 4);
    count = (unsigned)binfmt_le(sh + 34, 2);

    if(!table || table > bf->filesize || count > (bf->filesize - table) / 6)
      continue;

    if(i >= count) {
      i -= count;
      continue;
    }

    e = x + table + i * 6;
    l->section = n + 1;
    l->line = (unsigned)binfmt_le(e + 4, 2);
    l->name.str = "";

    if(l->line) {
      l->addr = binfmt_le(e, 4);
      l->offset = l->addr + raw;
    } else {
      uint64 sym = binfmt_le(e, 4);

      if(have && sym < t.count)
        binfmt_coff_entryname(&t, t.symbols + sym * t.entsize, &l->name);
    }

    ++*cursor;
    return 1;
  }

  return 0;
}
