#include "../binfmt_internal.h"
#include "../omf.h"

/* symbol reader of OMF objects: the entries of the PUBDEF and EXTDEF records
   of the first module. *cursor is the file offset after the last entry read */
int
binfmt_omf_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  const uint8 *body, *p, *end;
  size_t pos = 0, len;
  uint8 type;

  while(binfmt_omf_record(bf, &pos, &type, &body, &len)) {
    int pub = (type & 0xfe) == OMF_PUBDEF;
    unsigned group, segment = 0, typeindex, width, n, i;
    uint64 value = 0;
    binfmt_section sec;

    if(!pub && type != OMF_EXTDEF)
      continue;

    p = body;
    end = body + len;

    if((size_t)(end - x) <= *cursor)
      continue;

    if(pub) {
      if(!binfmt_omf_index(&p, end, &group) || !binfmt_omf_index(&p, end, &segment))
        continue;

      /* without a segment a frame number follows */
      if(!segment) {
        if(end - p < 2)
          continue;

        p += 2;
      }
    }

    if((size_t)(p - x) < *cursor)
      p = x + *cursor;

    if(p >= end || (n = *p++) > (size_t)(end - p))
      continue;

    s->name.str = (const char*)p;
    s->name.len = n;
    p += n;

    if(pub) {
      width = type & 1 ? 4 : 2;

      if((size_t)(end - p) < width)
        continue;

      for(i = 0; i < width; i++)
        value |= (uint64)p[i] << (i * 8);

      p += width;
    }

    if(!binfmt_omf_index(&p, end, &typeindex))
      continue;

    s->value = value;
    s->size = 0;
    s->section = segment;
    s->secflags = segment && binfmt_omf_segment(bf, segment, &sec) ? sec.flags : 0;

    if(pub)
      s->flags = BINFMT_GLOBAL | (s->secflags & BINFMT_X ? BINFMT_FUNC : BINFMT_OBJECT);
    else
      s->flags = BINFMT_GLOBAL | BINFMT_UNDEF;

    *cursor = (size_t)(p - x);
    return 1;
  }

  return 0;
}
