#include "../binfmt_internal.h"
#include "../omf.h"

/* the names of a LNAMES, EXTDEF or PUBDEF record, value is the offset of a
   public name. *cursor is the position in the record after the last name */
int
binfmt_omf_aux(const binfmt_file* bf, const binfmt_record* r, size_t* cursor, binfmt_field* f) {
  size_t pos = (size_t)r->offset, len;
  const uint8 *body, *p, *end;
  unsigned n, index, segment;
  uint8 type;
  int pub;

  if(!binfmt_omf_record(bf, &pos, &type, &body, &len))
    return 0;

  pub = (type & 0xfe) == OMF_PUBDEF;

  if(!pub && type != OMF_EXTDEF && type != OMF_LNAMES)
    return 0;

  p = body;
  end = body + len;

  if(pub) {
    if(!binfmt_omf_index(&p, end, &index) || !binfmt_omf_index(&p, end, &segment))
      return 0;

    /* without a segment a frame number follows */
    if(!segment) {
      if(end - p < 2)
        return 0;

      p += 2;
    }
  }

  if(*cursor > (size_t)(p - body))
    p = body + *cursor;

  if(p >= end || (n = *p++) > (size_t)(end - p))
    return 0;

  f->group = "aux";
  f->name = "name";
  f->value = 0;
  f->size = n;
  f->str.str = (const char*)p;
  f->str.len = n;
  p += n;

  if(pub) {
    unsigned width = type & 1 ? 4 : 2;

    if((size_t)(end - p) < width)
      return 0;

    f->value = binfmt_le(p, width);
    p += width;
  }

  if(type != OMF_LNAMES && !binfmt_omf_index(&p, end, &index))
    return 0;

  *cursor = (size_t)(p - body);
  return 1;
}
