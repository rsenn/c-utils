#include "../strview.h"

#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))

strview
strview_substring(const strview* src, int off, int len) {
  /* signed: an offset which reaches before the start must clamp to 0 */
  ptrdiff_t n = strview_SIZE(src), o = off, e = len;

  o = CLAMP(o < 0 ? o + n : o, 0, n);
  e = CLAMP((e < 0 ? e + n : e) - o, 0, n - o);

  return (strview){strview_PEEK(src, o), e};
}
