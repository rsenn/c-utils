#include "../wordexp.h"

/* where the system has wordexp() this file is not needed */
#ifndef WORDEXP_SYSTEM
#include "../windoze.h"
#include "../alloc.h"
#include "../byte.h"
#include "../env.h"
#include "../str.h"
#include "../stralloc.h"
#include "../glob.h"
#include "../wordexp.h"

/* the words found so far, the one being built and what it needs at its end */
struct words {
  wordexp_t* we;
  size_t offs;
  stralloc word, pattern; /* pattern: word with its quoted characters escaped */
  int started, magic;     /* a word begun, one with an unquoted wildcard */
};

static int
push(struct words* w, const char* s, size_t n) {
  wordexp_t* we = w->we;
  size_t len = w->offs + we->we_wordc;
  char** v = (char**)we->we_wordv;
  char* copy;

  /* one more for the word and one for the NULL behind it */
  if(!alloc_re(&v, (len + 1) * sizeof(char*), (len + 2) * sizeof(char*)))
    return WRDE_NOSPACE;
  we->we_wordv = v;

  if(!(copy = (char*)alloc(n + 1)))
    return WRDE_NOSPACE;

  byte_copy(copy, n, s);
  copy[n] = '\0';
  v[len] = copy;
  v[len + 1] = 0;
  we->we_wordc++;
  return 0;
}

/* ends the word: the files it matches, or the word itself if there are none */
static int
finish(struct words* w) {
  int ret = 0;

  if(!w->started)
    return 0;

  if(w->magic) {
    glob_t g;
    size_t i;

    stralloc_nul(&w->pattern);

    if(!glob(w->pattern.s, 0, 0, &g)) {
      for(i = 0; !ret && i < (size_t)g.gl_pathc; i++)
        ret = push(w, g.gl_pathv[i], str_len(g.gl_pathv[i]));
      globfree(&g);
    } else {
      ret = push(w, w->word.s, w->word.len);
    }
  } else {
    ret = push(w, w->word.s, w->word.len);
  }

  w->word.len = w->pattern.len = 0;
  w->started = w->magic = 0;
  return ret;
}

static int
add(struct words* w, char c, int quoted) {
  int wild = c == '*' || c == '?' || c == '[';

  w->started = 1;

  if(wild && !quoted)
    w->magic = 1;

  if(quoted && (wild || c == '\\'))
    stralloc_catc(&w->pattern, '\\');

  return stralloc_catc(&w->pattern, c) && stralloc_catc(&w->word, c) ? 0 : WRDE_NOSPACE;
}

static int
is_name_char(char c) {
  return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

/* *p is at a '$': appends the variable, split into words when not quoted */
static int
variable(struct words* w, const char** p, int quoted, int flags) {
  const char *s = *p + 1, *value;
  size_t n = 0;
  int brace = *s == '{', ret = 0;
  stralloc name = {0};

  if(*s == '(')
    return flags & WRDE_NOCMD ? WRDE_CMDSUB : WRDE_SYNTAX; /* no command substitution */

  s += brace;

  while(is_name_char(s[n]))
    n++;

  if(brace && (!n || s[n] != '}'))
    return WRDE_SYNTAX;

  if(!n) { /* a lone dollar */
    *p += 1;
    return add(w, '$', quoted);
  }

  *p = s + n + brace;

  if(!stralloc_copyb(&name, s, n) || !stralloc_nul(&name))
    return WRDE_NOSPACE;

  value = env_get(name.s);
  stralloc_free(&name);

  if(!value)
    return flags & WRDE_UNDEF ? WRDE_BADVAL : 0;

  for(; !ret && *value; value++) {
    if(!quoted && (*value == ' ' || *value == '\t' || *value == '\n'))
      ret = finish(w);
    else
      ret = add(w, *value, quoted);
  }

  return ret;
}

static int
expand(struct words* w, const char* p, int flags) {
  char quote = 0;
  int ret = 0;

  while(!ret && *p) {
    char c = *p;

    if(quote == '\'') {
      if(c == quote)
        quote = 0;
      else
        ret = add(w, c, 1);
      p++;
    } else if(c == '$') {
      ret = variable(w, &p, quote != 0, flags);
    } else if(c == '`') {
      ret = flags & WRDE_NOCMD ? WRDE_CMDSUB : WRDE_SYNTAX;
#if !WINDOWS_NATIVE
      /* on Windows a backslash separates the parts of a path */
    } else if(c == '\\' && p[1] && (!quote || str_chr("$`\"\\\n", p[1]) < 5)) {
      if(p[1] != '\n')
        ret = add(w, p[1], 1);
      p += 2;
#endif
    } else if(c == '"') {
      quote = quote ? 0 : '"';
      w->started = 1;
      p++;
    } else if(!quote && c == '\'') {
      quote = c;
      w->started = 1;
      p++;
    } else if(!quote && (c == ' ' || c == '\t')) {
      ret = finish(w);
      p++;
    } else if(!quote && str_chr("|&;<>()\n", c) < 8) {
      ret = WRDE_BADCHAR;
    } else {
      ret = add(w, c, quote != 0);
      p++;
    }
  }

  if(!ret && quote)
    ret = WRDE_SYNTAX;

  return ret ? ret : finish(w);
}

/* a minimal wordexp(3): splitting, quoting, $NAME, ${NAME} and wildcards;
 * no command substitution, arithmetic or tilde expansion */
int
wordexp(const char* words, wordexp_t* we, int flags) {
  struct words w = {0};
  int ret;

  if(flags & WRDE_REUSE)
    wordfree(we);

  w.we = we;
  w.offs = flags & WRDE_DOOFFS ? we->we_offs : 0;

  if(!(flags & WRDE_APPEND)) {
    we->we_wordc = 0;
    we->we_offs = w.offs;

    if(!(we->we_wordv = (void*)alloc_zero((w.offs + 1) * sizeof(char*))))
      return WRDE_NOSPACE;
  }

  ret = expand(&w, words, flags);
  stralloc_free(&w.word);
  stralloc_free(&w.pattern);

  if(ret && ret != WRDE_NOSPACE && !(flags & WRDE_APPEND))
    wordfree(we);

  return ret;
}

void
wordfree(wordexp_t* we) {
  size_t i, offs = we->we_offs;

  if(!we->we_wordv)
    return;

  for(i = 0; i < (size_t)we->we_wordc; i++)
    alloc_free(we->we_wordv[offs + i]);

  alloc_free(we->we_wordv);
  we->we_wordv = 0;
  we->we_wordc = 0;
}
#endif /* WORDEXP_SYSTEM */
