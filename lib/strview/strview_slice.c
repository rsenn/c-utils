#include "../strview.h"

#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))

strview
strview_slice(const strview* src, int start, int end) {
  /* signed: an offset which reaches before the start must clamp to 0 */
  ptrdiff_t n = strview_SIZE(src), s = start, e = end;

  s = CLAMP(s < 0 ? s + n : s, 0, n);
  e = CLAMP(e < 0 ? e + n : e, s, n);

  return (strview){strview_PEEK(src, s), e - s};
}
