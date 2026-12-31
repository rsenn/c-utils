#include "../pathmap.h"
#include "../byte.h"

/* pathmap_addb adds the rule spec[0..n) = "from=to" to m, trailing
 * slashes of from and to are dropped. Returns 0 for a rule without "="
 * unless it is a root rule. */
int
pathmap_addb(pathmap* m, const char* spec, size_t n, int root) {
  pathmap_rule r;
  size_t i = byte_chr(spec, n, '=');

  if(i == n && !root)
    return 0;

  r.root = !!root;
  r.from.str = spec;
  r.from.len = i == n ? 0 : i;
  r.to.str = i == n ? spec : spec + i + 1;
  r.to.len = i == n ? n : n - i - 1;

  while(r.from.len > 1 && r.from.str[r.from.len - 1] == '/')
    r.from.len--;

  while(r.to.len > 1 && r.to.str[r.to.len - 1] == '/')
    r.to.len--;

  array_catb(&m->rules, &r, sizeof(r));
  return !array_failed(&m->rules);
}
