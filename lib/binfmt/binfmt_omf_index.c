#include "../binfmt_internal.h"

/* reads the one or two byte index at *p and advances *p, 0 when it does not
   end before end */
int
binfmt_omf_index(const uint8** p, const uint8* end, unsigned* index) {
  const uint8* s = *p;

  if(s >= end)
    return 0;

  if(!(s[0] & 0x80)) {
    *index = s[0];
    *p = s + 1;
    return 1;
  }

  if(end - s < 2)
    return 0;

  *index = (s[0] & 0x7f) << 8 | s[1];
  *p = s + 2;
  return 1;
}
