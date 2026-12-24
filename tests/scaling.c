/* times each operation on n and on 4n elements; a ratio near 16 means it has
 * turned quadratic. Exits 1 if one exceeds LIMIT. */
#include <time.h>
#include "lib/buffer.h"
#include "lib/cbmap.h"
#include "lib/fmt.h"
#include "lib/hmap.h"
#include "lib/json.h"
#include "lib/stralloc.h"
#include "lib/strlist.h"
#include "lib/xml.h"

#define LIMIT 9 /* linear gives 4, n*log(n) below 5 */

static void
key(stralloc* sa, size_t i) {
  stralloc_copys(sa, "k");
  stralloc_catulong0(sa, i, 0);
}

static void
run_stralloc(size_t n) {
  stralloc sa = {0};
  size_t i;

  for(i = 0; i < n * 16; i++)
    stralloc_catb(&sa, "x", 1);
  stralloc_free(&sa);
}

static void
run_strlist(size_t n) {
  strlist sl;
  size_t i;

  strlist_init(&sl, '\0');
  for(i = 0; i < n * 4; i++)
    strlist_push(&sl, "item");
  strlist_free(&sl);
}

static void
run_hmap(size_t n) {
  HMAP_DB* db = 0;
  stralloc k = {0};
  size_t i;

  hmap_init(1024, &db);
  for(i = 0; i < n; i++) {
    key(&k, i);
    hmap_set(&db, k.s, k.len, "v", 1);
  }
  hmap_destroy(&db);
  stralloc_free(&k);
}

static void
run_cbmap(size_t n) {
  cbmap_t map = cbmap_new();
  stralloc k = {0};
  size_t i;

  for(i = 0; i < n; i++) {
    key(&k, i);
    cbmap_insert(map, k.s, k.len, "v", 1);
  }
  cbmap_destroy(&map);
  stralloc_free(&k);
}

static void
run_json(size_t n) {
  stralloc sa = {0};
  jsonval* v;
  size_t i;

  stralloc_copys(&sa, "{");
  for(i = 0; i < n; i++) {
    stralloc_cats(&sa, i ? ",\"k" : "\"k");
    stralloc_catulong0(&sa, i, 0);
    stralloc_cats(&sa, "\":[1,\"s\"]");
  }
  stralloc_cats(&sa, "}");

  if((v = json_parse_text(sa.s, sa.len)))
    json_free(v);
  stralloc_free(&sa);
}

static void
run_xml(size_t n) {
  stralloc sa = {0};
  buffer b;
  xmlnode* doc;
  size_t i;

  stralloc_copys(&sa, "<r>");
  for(i = 0; i < n; i++)
    stralloc_cats(&sa, "<e a=\"1\">t</e>");
  stralloc_cats(&sa, "</r>");

  buffer_frombuf(&b, sa.s, sa.len);
  if((doc = xml_read_tree(&b)))
    xml_free(doc);
  stralloc_free(&sa);
}

static const struct {
  const char* name;
  void (*run)(size_t);
  size_t n;
} ops[] = {
    {"stralloc_catb", run_stralloc, 50000},
    {"strlist_push", run_strlist, 20000},
    {"hmap_set", run_hmap, 20000},
    {"cbmap_insert", run_cbmap, 20000},
    {"json_parse_text", run_json, 10000},
    {"xml_read_tree", run_xml, 10000},
};

/* the fastest of three runs, in microseconds */
static unsigned long
measure(void (*run)(size_t), size_t n) {
  clock_t best = 0, t;
  int i;

  for(i = 0; i < 3; i++) {
    t = clock();
    run(n);
    t = clock() - t;

    if(!i || t < best)
      best = t;
  }
  return (unsigned long)(best * (1000000.0 / CLOCKS_PER_SEC));
}

int
main(void) {
  unsigned long small, big;
  size_t i;
  int ret = 0;

  for(i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
    small = measure(ops[i].run, ops[i].n);
    big = measure(ops[i].run, ops[i].n * 4);

    buffer_puts(buffer_1, ops[i].name);
    buffer_puts(buffer_1, ": ");
    buffer_putulong(buffer_1, small);
    buffer_puts(buffer_1, " us, 4n ");
    buffer_putulong(buffer_1, big);
    buffer_puts(buffer_1, " us");

    /* below a millisecond the clock tells nothing */
    if(big > LIMIT * (small > 1000 ? small : 1000)) {
      buffer_puts(buffer_1, "  TOO SLOW");
      ret = 1;
    }
    buffer_putnlflush(buffer_1);
  }
  return ret;
}
