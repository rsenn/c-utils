/* Borland MAKE only: !if blocks for both compiler families, path rules
 * which compile in batches with {$< } */
#include "bmake.h"
#include "compiler.h"
#include "is.h"
#include "path.h"
#include "../../lib/str.h"
#include "../../lib/byte.h"
#include "../../lib/alloc.h"
#include "../../lib/set.h"

/* the variables whose values depend on the compiler */
static const char* const branch_vars[] = {"CC", "CXX", "CFLAGS", "CPPFLAGS", "LDFLAGS", "STDC_LIBS", "DEFS"};

#define NUM_VARS (sizeof(branch_vars) / sizeof(branch_vars[0]))

/* values as strlist text, set is false for a variable which did not exist */
typedef struct {
  stralloc value[NUM_VARS];
  bool set[NUM_VARS];
} snapshot_t;

static snapshot_t other_base, primary_base;
static stralloc other_link;
static const char *primary_name, *other_name;
static int branching;

/* one path rule: sources of one extension, one source and object directory */
typedef struct group_s {
  struct group_s* next;
  stralloc srcdir, objdir;
  const char* ext;
  array rules;
} group_t;

static int
borland(const char* compiler) {
  return !infile && !build_tool && compiler && str_start(compiler, "bcc") &&
         (str_start(tools.make, "borland") || str_start(tools.make, "bmake"));
}

int
bmake_branching(void) {
  return branching;
}

static void
snapshot_take(snapshot_t* s) {
  size_t i;

  for(i = 0; i < NUM_VARS; i++) {
    stralloc_zero(&s->value[i]);

    if((s->set[i] = var_isset(branch_vars[i])))
      stralloc_copy(&s->value[i], &var_list(branch_vars[i], ' ')->value.sa);
  }
}

static void
snapshot_restore(const snapshot_t* s) {
  size_t i;

  for(i = 0; i < NUM_VARS; i++) {
    if(s->set[i])
      stralloc_copy(&var_list(branch_vars[i], ' ')->value.sa, &s->value[i]);
    else
      var_unset(branch_vars[i]);
  }
}

/* both compilers take -o$@ without a space */
static void
join_output_option(void) {
  stralloc_replaces(&commands.compile, "-o $@", "-o$@");
}

int
bmake_compiler_type(const char* compiler) {
  snapshot_t before;

  if(!borland(compiler) || *cross_compile)
    return set_compiler_type(compiler);

  byte_zero(&before, sizeof(before));
  snapshot_take(&before);

  primary_name = str_contains(compiler, "55") || str_contains(compiler, "56") || str_contains(compiler, "60")
                     ? "bcc55"
                     : "bcc102";
  other_name = str_equal(primary_name, "bcc55") ? "bcc102" : "bcc55";

  if(!set_compiler_type(other_name))
    return 0;

  snapshot_take(&other_base);
  stralloc_copy(&other_link, &commands.link);

  snapshot_restore(&before);
  ilink_by_hand = 0;

  if(!set_compiler_type(compiler))
    return 0;

  snapshot_take(&primary_base);
  join_output_option();
  branching = 1;
  return 1;
}

/* the other family's defaults plus what was added to the primary's since */
static void
other_value(size_t i, const strlist* final, strlist* out) {
  strlist base;
  const char* x;
  size_t n;

  base.sep = ' ';
  base.sa = primary_base.value[i];
  stralloc_copy(&out->sa, &other_base.value[i]);

  strlist_foreach(final, x, n) {
    if(n && !strlist_containsb(&base, x, n))
      strlist_pushb_unique(out, x, n);
  }
}

static void
put_assignment(stralloc* out, const char* name, const strlist* value) {
  stralloc_catm(out, name, " = ", NULL);
  strlist_joinq(value, out, ' ', '"');
  stralloc_cats(out, newline);
}

void
bmake_variables(stralloc* out) {
  stralloc mine, theirs;
  size_t i;

  if(!branching)
    return;

  stralloc_init(&mine);
  stralloc_init(&theirs);

  for(i = 0; i < NUM_VARS; i++) {
    const char* name = branch_vars[i];
    strlist *final, alt;

    if(!var_isset(name))
      continue;

    final = &var_list(name, ' ')->value;

    /* a compiler name given by the user holds for both */
    if(i < 2 && (final->sa.len != primary_base.value[i].len ||
                 byte_diff(final->sa.s, final->sa.len, primary_base.value[i].s)))
      continue;

    strlist_init(&alt, ' ');
    other_value(i, final, &alt);

    if(alt.sa.len != final->sa.len || byte_diff(alt.sa.s, alt.sa.len, final->sa.s)) {
      put_assignment(&theirs, name, &alt);
      put_assignment(&mine, name, final);
      var_unset(name);
    }

    strlist_free(&alt);
  }

  if(mine.len) {
    stralloc_catm(out,
                           "# compiler family, e.g. make -DBCC=",
                           other_name,
                           newline,
                           "!if !$d(BCC)",
                           newline,
                           "BCC = ",
                           primary_name,
                           newline,
                           "!endif",
                           newline,
                           "!if \"$(BCC)\" == \"",
                           other_name,
                           "\"",
                           newline, NULL);
    stralloc_cat(out, &theirs);
    stralloc_catm(out, "!else", newline, NULL);
    stralloc_cat(out, &mine);
    stralloc_catm(out, "!endif", newline, newline, NULL);
  }

  stralloc_free(&mine);
  stralloc_free(&theirs);
}

void
bmake_link_command(target* rule, stralloc* cmd, build_tool_t tool, const char* quote, char psa, const char* sep) {
  stralloc recipe, alt, out;

  if(!branching || !stralloc_equal(&rule->recipe, &commands.link) || stralloc_equal(&other_link, &commands.link))
    return;

  stralloc_init(&alt);
  stralloc_init(&out);

  recipe = rule->recipe;
  rule->recipe = other_link;
  rule->recipe.a = 0;
  rule_command(rule, &alt, tool, quote, psa, sep, tools.make);
  rule->recipe = recipe;

  stralloc_remove_all(&alt, "\0", 1);
  stralloc_replaces(&alt, "\n\t|", "\n|");

  stralloc_catm(&out, newline, "!if \"$(BCC)\" == \"", other_name, "\"", newline, "\t", NULL);
  stralloc_cat(&out, &alt);
  stralloc_catm(&out, newline, "!else", newline, "\t", NULL);
  stralloc_cat(&out, cmd);
  stralloc_catm(&out, newline, "!endif", NULL);

  stralloc_copy(cmd, &out);
  stralloc_free(&out);
  stralloc_free(&alt);
}

/* the single C or C++ source of a plain compile rule, 0 for any other */
static const char*
compile_source(target* rule, size_t* len) {
  const char *s, *source = 0;
  bucket_t* it;
  size_t n;

  if(rule->disabled || rule->vars.sa.len || !str_end(rule->name, exts.obj))
    return 0;

  if(rule->recipe.len && !stralloc_equal(&rule->recipe, &commands.compile))
    return 0;

  set_foreach_ordered(&rule->prereq, it, s, n) {
    if(!is_source_b(s, n) || (n > 2 && !byte_diff(s + n - 2, 2, ".h")))
      continue;

    if(source)
      return 0;

    source = s;
    *len = n;
  }

  return source;
}

/* directory of x[0..n), "." without one */
static void
dir_of(const char* x, size_t n, char psm, stralloc* out) {
  size_t i = n;

  while(i && x[i - 1] != '/' && x[i - 1] != '\\')
    --i;

  if(i > 1)
    stralloc_copyb(out, x, i - 1);
  else
    stralloc_copys(out, ".");

  stralloc_replacec(out, psm == '/' ? '\\' : '/', psm);
  stralloc_nul(out);
}

/* the stem of a path: between the last separator and the last dot */
static size_t
stem_of(const char* x, size_t n, const char** stem) {
  size_t i = n, dot = n;

  while(i && x[i - 1] != '/' && x[i - 1] != '\\')
    --i;

  while(dot > i && x[dot - 1] != '.')
    --dot;

  *stem = x + i;
  return dot > i ? dot - 1 - i : n - i;
}

static group_t*
group_find(group_t** list, const stralloc* srcdir, const stralloc* objdir, const char* ext) {
  group_t *g, **p;

  for(p = list; (g = *p); p = &g->next)
    if(stralloc_equal(&g->srcdir, srcdir) && stralloc_equal(&g->objdir, objdir) && str_equal(g->ext, ext))
      return g;

  g = *p = alloc_zero(sizeof(group_t));
  stralloc_copy(&g->srcdir, srcdir);
  stralloc_copy(&g->objdir, objdir);
  stralloc_nul(&g->srcdir);
  stralloc_nul(&g->objdir);
  g->ext = ext;
  return g;
}

static void
put_path_rule(buffer* out, const group_t* g) {
  const char* objdir = g->objdir.s;
  stralloc cmd, repl;

  stralloc_init(&cmd);
  stralloc_init(&repl);
  stralloc_copy(&cmd, &commands.compile);
  stralloc_catm(&repl, "-n", objdir, NULL);
  stralloc_nul(&repl);
  stralloc_replaces(&cmd, "-o $@", repl.s);
  stralloc_replaces(&cmd, "-o$@", repl.s);
  stralloc_replaces(&cmd, "$<", "{$< }");

  buffer_putm_internal(out, "{", g->srcdir.s, "}", g->ext, "{", objdir, "}", exts.obj, ":", newline, "\t", NULL);
  buffer_putsa(out, &cmd);
  buffer_putm_internal(out, newline, newline, NULL);

  stralloc_free(&cmd);
  stralloc_free(&repl);
}

void
bmake_implicit_rules(buffer* out, char psm) {
  group_t *list = 0, *g, *next;
  stralloc srcdir, objdir;
  MAP_PAIR_T t;

  if(!borland(tools.compiler) ||
     (!stralloc_contains(&commands.compile, "-o$@") && !stralloc_contains(&commands.compile, "-o $@")))
    return;

  stralloc_init(&srcdir);
  stralloc_init(&objdir);

  MAP_FOREACH(rule_map, t) {
    target* rule = MAP_ITER_VALUE(t);
    const char *source, *stem, *ostem, *ext;
    size_t len, slen, olen;

    if(!(source = compile_source(rule, &len)))
      continue;

    slen = stem_of(source, len, &stem);
    olen = stem_of(rule->name, str_len(rule->name), &ostem);

    /* bcc32 -n names the object after the source, paths stay unquoted */
    if(slen != olen || byte_diff(stem, slen, ostem) || byte_chr(source, len, ' ') < len ||
       rule->name[str_chr(rule->name, ' ')])
      continue;

    dir_of(source, len, psm, &srcdir);
    dir_of(rule->name, str_len(rule->name), psm, &objdir);

    if(len > 4 && !byte_diff(source + len - 4, 4, ".cpp"))
      ext = ".cpp";
    else if(len > 2 && !byte_diff(source + len - 2, 2, ".c"))
      ext = ".c";
    else
      continue;

    g = group_find(&list, &srcdir, &objdir, ext);
    array_catb(&g->rules, (const char*)&rule, sizeof(rule));
  }

  /* an empty .SUFFIXES lets path rules win over those of builtins.mak */
  if(list)
    buffer_putm_internal(out, ".SUFFIXES:", newline, newline, NULL);

  for(g = list; g; g = next) {
    target** p;

    put_path_rule(out, g);

    array_foreach_t(&g->rules, p) {
      if((*p)->recipe.a)
        stralloc_free(&(*p)->recipe);

      stralloc_init(&(*p)->recipe);
    }

    next = g->next;
    array_reset(&g->rules);
    stralloc_free(&g->srcdir);
    stralloc_free(&g->objdir);
    alloc_free(g);
  }

  buffer_flush(out);
  stralloc_free(&srcdir);
  stralloc_free(&objdir);
}
