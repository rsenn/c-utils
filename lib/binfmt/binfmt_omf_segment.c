#include "../binfmt_internal.h"
#include "../omf.h"
#include "../byte.h"

/* s ends with the text suffix */
static int
ends_with(const strview* s, const char* suffix, size_t n) {
  return s->len >= n && byte_equal(s->str + s->len - n, n, suffix);
}

/* the segment number index, counted from 1 over the SEGDEF records. The
   flags follow from the class name. Returns 1, or 0 past the last */
int
binfmt_omf_segment(const binfmt_file* bf, size_t index, binfmt_section* s) {
  size_t pos = 0, len, n = 0;
  const uint8 *body, *p, *end;
  uint8 type;

  while(binfmt_omf_record(bf, &pos, &type, &body, &len)) {
    unsigned attr, width, nameindex = 0, classindex = 0, i;
    uint64 size = 0;
    strview klass;

    if((type & 0xfe) != OMF_SEGDEF || ++n != index)
      continue;

    p = body;
    end = body + len;
    width = type & 1 ? 4 : 2;

    if(p >= end)
      return 0;

    attr = *p++;

    /* an absolute segment has a frame number and an offset */
    if(!(attr >> 5)) {
      if(end - p < 3)
        return 0;

      p += 3;
    }

    if((size_t)(end - p) < width)
      return 0;

    for(i = 0; i < width; i++)
      size |= (uint64)p[i] << (i * 8);

    p += width;

    /* the B bit stands for the one size the field cannot hold */
    if((attr & 2) && !size)
      size = (uint64)1 << (width * 8);

    if(!binfmt_omf_index(&p, end, &nameindex) || !binfmt_omf_index(&p, end, &classindex))
      return 0;

    binfmt_omf_name(bf, nameindex, &s->name);
    binfmt_omf_name(bf, classindex, &klass);

    s->index = index;
    s->addr = 0;
    s->size = size;
    s->offset = 0;
    s->filesize = 0;

    if(ends_with(&klass, "CODE", 4))
      s->flags = BINFMT_R | BINFMT_X;
    else if(ends_with(&klass, "DATA", 4))
      s->flags = BINFMT_R | BINFMT_W;
    else if(ends_with(&klass, "BSS", 3) || ends_with(&klass, "STACK", 5))
      s->flags = BINFMT_R | BINFMT_W | BINFMT_BSS;
    else
      s->flags = BINFMT_R;

    return 1;
  }

  return 0;
}
