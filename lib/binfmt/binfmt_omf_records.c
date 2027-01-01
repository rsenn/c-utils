#include "../binfmt_internal.h"
#include "../omf.h"

/* the records of the first module, *cursor is the file offset of the next */
int
binfmt_omf_records(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  static const struct {
    uint8 type;
    const char* name;
  } kinds[] = {{OMF_THEADR, "THEADR"}, {OMF_LHEADR, "LHEADR"}, {OMF_COMENT, "COMENT"},
               {OMF_EXTDEF, "EXTDEF"}, {OMF_PUBDEF, "PUBDEF"}, {OMF_LINNUM, "LINNUM"},
               {OMF_LNAMES, "LNAMES"}, {OMF_SEGDEF, "SEGDEF"}, {OMF_GRPDEF, "GRPDEF"},
               {OMF_FIXUPP, "FIXUPP"}, {OMF_LEDATA, "LEDATA"}, {OMF_LIDATA, "LIDATA"},
               {OMF_COMDEF, "COMDEF"}, {OMF_LEXTDEF, "LEXTDEF"}, {OMF_LPUBDEF, "LPUBDEF"},
               {OMF_COMDAT, "COMDAT"}};
  size_t pos = *cursor, len, i;
  const uint8* body;
  uint8 type;

  if(!binfmt_omf_record(bf, &pos, &type, &body, &len))
    return 0;

  r->offset = *cursor;

  {
    size_t at = 0, n;

    for(n = 0; at < *cursor && binfmt_omf_record(bf, &at, &type, &body, &len); n++) {
    }

    r->number = n;
    pos = *cursor;

    if(!binfmt_omf_record(bf, &pos, &type, &body, &len))
      return 0;
  }

  r->size = pos - *cursor;
  r->type = type;
  r->kind = "";

  /* an odd type is the 32 bit variant of the even one */
  for(i = 0; i < sizeof(kinds) / sizeof(*kinds); i++)
    if(kinds[i].type == type || kinds[i].type == (type & 0xfe))
      r->kind = kinds[i].name;

  r->bind = "";
  r->name.str = "";
  *cursor = pos;
  return 1;
}
