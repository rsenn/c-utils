#include "../binfmt_internal.h"
#include "../byte.h"

/* the image has passed binfmt_init_coff() */
int
binfmt_coff_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  binfmt_coff_symtab t;
  const uint8* sh;
  uint32 chars;

  binfmt_coff_table(bf, &t);

  if(*cursor >= t.nsections)
    return 0;

  sh = t.sections + (*cursor)++ * 40;
  chars = (uint32)binfmt_le(sh + 36, 4);

  s->name.str = (const char*)sh;
  s->name.len = byte_chr(s->name.str, 8, '\0');
  binfmt_coff_name(&t, bf, s);
  s->index = *cursor;

  s->addr = binfmt_le(sh + 12, 4) << binfmt_coff_shift(&t, chars);
  s->size = binfmt_le(sh + 16, 4);
  s->offset = binfmt_le(sh + 20, 4);
  s->filesize = chars & 0x80 ? 0 : s->size;
  s->flags = binfmt_coff_scnflags(&t, chars);
  s->rawflags = chars;
  s->align = !t.microchip && (chars >> 20 & 0xf) ? (uint64)1 << ((chars >> 20 & 0xf) - 1) : 0;

  return 1;
}
