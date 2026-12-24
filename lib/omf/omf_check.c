#include "../omf.h"

/* the names of a record have to end inside it */
static int
names_ok(omf_record* r) {
  const unsigned char *p, *end = omf_record_end(r);
  int16 index;

  if(r->type != OMF_LNAMES && r->type != OMF_EXTDEF && (r->type & 0xfe) != OMF_PUBDEF)
    return 1;

  /* group, segment and frame fields of an empty PUBDEF */
  if((r->type & 0xfe) == OMF_PUBDEF && uint16_get(&r->length) < 3)
    return 0;

  p = omf_record_begin(r);

  if(p > end)
    return 0;

  while(p < end) {
    if((size_t)(end - p) < 1u + p[0])
      return 0;

    p += 1 + p[0];

    if(r->type == OMF_LNAMES)
      continue;

    if((r->type & 0xfe) == OMF_PUBDEF) {
      if(end - p < 2 + (r->type & 1) * 2)
        return 0;

      p += 2 + (r->type & 1) * 2;
    }

    if(p >= end)
      return 0;

    p = omf_read_index((void*)p, &index);

    if(p > end)
      return 0;
  }

  return 1;
}

/* checks that an OMF object or library of size bytes starts with a header
 * record and that every record and name in it is complete. returns NULL if so,
 * otherwise a text that says what is wrong */
const char*
omf_check(void* base, size_t size) {
  unsigned char* x = base;
  size_t pos = 0;

  if(size < 3 || (x[0] != OMF_THEADR && x[0] != OMF_LHEADR && x[0] != OMF_LIBHEAD))
    return "not an OMF file";

  while(pos < size) {
    omf_record* r = (omf_record*)(x + pos);
    size_t len;

    if(size - pos < 3 || (len = uint16_get(&r->length)) > size - pos - 3)
      return "truncated record";

    if(!names_ok(r))
      return "a name reaches past its record";

    /* what follows the end of a library is its dictionary */
    if(r->type == OMF_LIBEND)
      break;

    pos += 3 + len;
  }

  return 0;
}
