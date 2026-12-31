#include "../pathmap_internal.h"
#include "../byte.h"

/* pathmap_match returns how many bytes of p[0..n) rule r consumes, or
 * (size_t)-1. An empty "from" matches every absolute path and consumes
 * nothing. A root rule does not apply to a path that already starts
 * with its root. */
size_t
pathmap_match(const pathmap_rule* r, const char* p, size_t n) {
  if(!n || *p != '/')
    return (size_t)-1;

  if(r->root && r->to.len && n >= r->to.len && byte_equal(p, r->to.len, r->to.str) &&
     (n == r->to.len || p[r->to.len] == '/' || r->to.str[r->to.len - 1] == '/'))
    return (size_t)-1;

  if(!r->from.len)
    return 0;

  if(n < r->from.len || !byte_equal(p, r->from.len, r->from.str))
    return (size_t)-1;

  if(n > r->from.len && p[r->from.len] != '/')
    return (size_t)-1;

  return r->from.len;
}
