#include "../strlist.h"

char*
strlist_at(const strlist* sl, size_t i) {
  size_t p, l = 0;

  if(sl->sa.s == 0)
    return 0;

  for(p = 0; p < sl->sa.len; ++p) {
    if(l == i)
      return &sl->sa.s[p];

    if(sl->sa.s[p] == sl->sep)
      ++l;
  }

  /* i one past the last item: the exclusive upper bound of strlist_range().
   * l counts the separators, which is the item count when the list ends in
   * one, and one less when it does not */
  if(l == i || l + 1 == i)
    return &sl->sa.s[sl->sa.len];

  return 0;
}
