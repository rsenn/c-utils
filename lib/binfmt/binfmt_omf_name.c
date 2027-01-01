#include "../binfmt_internal.h"
#include "../omf.h"

/* the LNAMES entry number index, counted from 1 over all LNAMES records of
   the module; empty for 0 and for an index past the last */
void
binfmt_omf_name(const binfmt_file* bf, unsigned index, strview* name) {
  size_t pos = 0, len;
  const uint8* body;
  uint8 type;
  unsigned n = 0;

  name->str = "";
  name->len = 0;

  while(binfmt_omf_record(bf, &pos, &type, &body, &len)) {
    size_t i = 0;

    if(type != OMF_LNAMES)
      continue;

    while(i < len && body[i] < len - i) {
      if(++n == index) {
        name->str = (const char*)body + i + 1;
        name->len = body[i];
        return;
      }

      i += 1 + body[i];
    }
  }
}
