#include "../../lib/unix.h"
#include "../../lib/buffer.h"
#include "../../lib/dirlist.h"
#include "../../lib/errmsg.h"
#include "../../lib/path.h"
#include "../../lib/stralloc.h"
#include "../../lib/strlist.h"
#include "../../lib/windoze.h"
#include "../../lib/str.h"
#include "../../lib/byte.h"

#define is_sep(c) (byte_chr(PATHSEP_S_MIXED, sizeof(PATHSEP_S_MIXED) - 1, (c)) < sizeof(PATHSEP_S_MIXED) - 1)
#include "../../lib/array.h"
#include "../../lib/bool.h"
#include "../../lib/debug.h"
#include <string.h>

#define MAP_USE_HMAP 1
#include "../../lib/map.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
/*
typedef enum {
  MIX, UNX, WIN
} path_format;*/

/*typedef int path_format;

#define MIX 0
#define UNX 1
#define WIN 2*/

struct mount_entry {
  const char* device;
  const char* mountpoint;
};

static strlist relative_to;
static char separator[2];
static stralloc delims;
static path_format format;
static int absolute = 0, canonical = 0, dereference = 0;
static stralloc cwd;
#if defined(__MINGW32__) || defined(__MSYS__)
static stralloc mingw, msys;
#endif
static MAP_T mtab;

#define tolower(c) ((c) >= 'A' && (c) <= 'Z' ? (c) + 0x20 : (c))
#define toupper(c) ((c) >= 'a' && (c) <= 'z' ? (c) - 0x20 : (c))
#define toslash(c) ((c) == '\\' ? '/' : (c))

int
path_diffb(const char* s, size_t len, const char* t) {
  unsigned char x, y;

  while(len > 0) {
    --len;
    x = tolower(*s);
    x = toslash(x);
    y = tolower(*t);
    y = toslash(y);

    if(x != y)
      return ((int)(unsigned int)x) - ((int)(unsigned int)y);

    ++s;
    ++t;
  }

  return 0;
}

void
strlist_from_path(strlist* sl, const char* p) {
  char* dp = delims.s;

  if(*dp == sl->sep && delims.len > 1)
    ++dp;

  stralloc_copys(&sl->sa, p);
}

#if defined(__CYGWIN__) || defined(__MSYS__)
#include <sys/cygwin.h>
#ifndef MAX_PATH
#define MAX_PATH 260
#endif

#if (!defined(__MSYS__) && !defined(HAVE_CYGWIN_CONV_PATH)) || (defined(__MSYS__) && defined(__x86_64__))
#define HAVE_CYGWIN_CONV_PATH 1
#endif

#ifdef HAVE_CYGWIN_CONV_PATH
#define cygwin_conv_to_win32_path(from, to) cygwin_conv_path(CCP_POSIX_TO_WIN_A, (from), (to), MAX_PATH)
#define cygwin_conv_to_posix_path(from, to) cygwin_conv_path(CCP_WIN_A_TO_POSIX, (from), (to), MAX_PATH)
#endif

void
pathconv(const char* path, stralloc* sa) {
  stralloc_ready(sa, MAX_PATH);

  switch(format) {
    case MIX:
    case WIN:
      cygwin_conv_to_win32_path(path, sa->s);
      sa->len = str_len(sa->s);
      break;
    case UNX:
      cygwin_conv_to_posix_path(path, sa->s);
      sa->len = str_len(sa->s);
      break;
  }

  if(format == MIX) {
    size_t i;

    for(i = 0; i < sa->len; ++i)

      if(sa->s[i] == '\\')
        sa->s[i] = '/';
  }
}
#endif

typedef struct {
  char* s;
  size_t n;
} blob_t;

static int
mounts_read(MAP_T map) {
  buffer in;
  stralloc line;
  int ret = 0;
  blob_t dev = {0, 0}, mnt = {0, 0};

  if(buffer_readfile(&in, "/proc/mounts"))
    return -1;

  stralloc_init(&line);

  while(buffer_getnewline_sa(&in, &line) > 0) {
    stralloc_nul(&line);

    dev.s = line.s;
    dev.n = str_find(dev.s, " /");
    dev.s[dev.n] = '\0';
    mnt.s = dev.s + dev.n + 1;

    while(*mnt.s && *mnt.s == ' ')
      ++mnt.s;

    mnt.n = str_chr(mnt.s, ' ');
    mnt.s[mnt.n] = '\0';

    if(str_start(mnt.s, "/cygdrive/") /*&& mnt.n == 10*/) {
      blob_t tmp = mnt;
      mnt = dev;

      tmp.s[0] = (tmp.s[10]);
      tmp.s[1] = ':';
      tmp.s[2] = '\0';
      tmp.n = 2;

      dev = tmp;
    }

    MAP_INSERT2(map, dev.s, dev.n + 1, mnt.s, mnt.n + 1);

#ifdef DEBUG_OUTPUT_
    buffer_putm_internal(buffer_2, "mounts_read() device: ", dev.s ? dev.s : "(null)", " ", NULL);
    buffer_putm_internal(buffer_2, "mountpoint: ", mnt.s ? mnt.s : "(null)", "\n", NULL);
    buffer_flush(buffer_2);
#endif

    ++ret;
  }

  return ret;
}

typedef struct {
  const char* s;
  size_t n;
} column_t;

static column_t
KEY(const MAP_PAIR_T pair) {
  column_t ret;
  ret.s = MAP_ITER_KEY(pair);
  /* MAP_ITER_KEY_LEN, under MAP_USE_HMAP, returns the raw length given
   * at insertion time -- mounts_add()/mounts_read() always insert with
   * str_len(x) + 1 (to store the NUL), so that raw length is one past
   * the actual string length. mounts_match()'s prefix comparisons need
   * the real length, so recompute it here instead of trusting the
   * stored one. */
  ret.n = str_len(ret.s);
  return ret;
}

static column_t
VAL(const MAP_PAIR_T pair) {
  column_t ret;
  ret.s = MAP_ITER_VALUE(pair);
  ret.n = str_len(ret.s);
  return ret;
}

static const char*
mounts_match(MAP_T map, const char* path, size_t pathlen, size_t* matchlen, int col, bool first) {
  bool matched;
  MAP_PAIR_T t;
  column_t cols[2], ret = {0, 0}, *search = &cols[!!col], *replacement = &cols[!col];

  MAP_FOREACH(map, t) {
    cols[0] = KEY(t);
    cols[1] = VAL(t);

    matched = search->n >= ret.n && search->n <= pathlen && !path_diffb(path, search->n, search->s) &&
              (search->n == pathlen || (search->n < pathlen && is_sep(path[search->n])));

#ifdef DEBUG_OUTPUT_
    buffer_putulong(buffer_2, matched);
    buffer_puts(buffer_2, " mounts_match(map, ");
    buffer_put(buffer_2, path, pathlen);
    buffer_puts(buffer_2, "\", ");

    buffer_putulong(buffer_2, col);
    buffer_puts(buffer_2, ", ");
    buffer_puts(buffer_2, first ? "true" : "false");
    buffer_puts(buffer_2, ") device: ");
    buffer_put(buffer_2, cols[0].s, cols[0].n);
    buffer_puts(buffer_2, " mountpoint: ");
    buffer_put(buffer_2, cols[1].s, cols[1].n);
    buffer_putnlflush(buffer_2);
#endif

    if(matched) {
      if(matchlen)
        *matchlen = search->n;

      ret.s = replacement->s;
      ret.n = search->n;

      if(first)
        break;
    }
  }

  return ret.s;
}

static const char*
mounts_replace(MAP_T map, stralloc* sa, int col, bool first) {
  const char* mount;
  size_t len;

#ifdef DEBUG_OUTPUT_
  debug_sa("before replace", sa);
#endif

  if((mount = mounts_match(mtab, sa->s, sa->len, &len, col, first))) {
    size_t mountlen = str_len(mount);

#ifdef DEBUG_OUTPUT_
    debug_str("found mount", mount);
#endif

    while(mountlen && is_sep(mount[mountlen - 1]))
      --mountlen;

    stralloc_replace(sa, 0, len, mount, mountlen);
    stralloc_nul(sa);

#ifdef DEBUG_OUTPUT_
    debug_sa("after replace", sa);
#endif
  }
  return mount;
}

static void
mounts_add(MAP_T map, const char* dev, const char* mnt) {
#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "mounts_add(map, \"");
  buffer_puts(buffer_2, dev);
  buffer_puts(buffer_2, "\",  \"");

  buffer_puts(buffer_2, mnt);
  buffer_puts(buffer_2, "\")");
  buffer_putnlflush(buffer_2);
#endif

  MAP_INSERT2(map, dev, str_len(dev) + 1, (void*)mnt, str_len(mnt) + 1);
}

#if defined(__MINGW32__) || defined(__MSYS__)
static int
msys_root(stralloc* sa) {
  char buf[PATH_MAX + 1];
  int ret = 0;
  const char* s;

  stralloc_zero(sa);

#if defined(__MSYS__) || defined(__CYGWIN__)
  if(cygwin_conv_path(CCP_POSIX_TO_WIN_A, "/", buf, sizeof(buf)) == 0) {
    path_dirname_s(buf, sa);
    ret = 1;
  }
#endif

  if(!ret && (s = getenv("MSYS_PREFIX"))) {
    path_dirname_s(s, sa);
    ret = 1;
  }

#if defined(__MSYS__) || defined(__CYGWIN__)
  if(!ret && (s = getenv("MSYSTEM_PREFIX"))) {
    cygwin_conv_to_win32_path(s, buf);
    path_dirname_s(buf, sa);
    ret = 1;
  }
#endif

  if(ret)
    stralloc_replacec(sa, '\\', '/');

  return ret;
}

static int
mingw_prefix(stralloc* sa) {
  const char* s;
  stralloc root;
  stralloc_init(&root);
  msys_root(&root);

  stralloc_zero(sa);

  if((s = getenv("MINGW_PREFIX"))) {
    path_rel_sa(sa, s, str_len(s), root.s, str_len(root.s));
    stralloc_inserts(sa, "/", 0);
    return 1;
  }
  return 0;
}
#endif

#if !WINDOWS_NATIVE && !defined(__CYGWIN__) && !defined(__MSYS__)
/* Read drive-letter symlinks out of a Wine prefix's dosdevices/ (as
 * created by winecfg) into the same dev/mountpoint map used for
 * cygwin's /proc/mounts, so --windows/--mixed can produce a path with
 * a drive prefix that's valid when handed to a program running under
 * `wine`. */
static int
wine_mounts_read(MAP_T map) {
  const char *wineprefix, *home;
  stralloc prefix, full, target, key;
  arena ar;
  struct dirlist dl;
  char *rec, *name;
  int ret = 0;

  stralloc_init(&prefix);

  if((wineprefix = getenv("WINEPREFIX")) && *wineprefix) {
    stralloc_copys(&prefix, wineprefix);
  } else {
    home = getenv("HOME");
    stralloc_copys(&prefix, home ? home : "");
    stralloc_cats(&prefix, "/.wine");
  }

  stralloc_cats(&prefix, "/dosdevices");
  stralloc_nul(&prefix);

  arena_init(&ar, &arena_heap, 0);
  dl = dirlist_read(&ar, prefix.s, 0);

  if(!dl.s) {
    arena_free(&ar);
    stralloc_free(&prefix);
    return -1;
  }

  stralloc_init(&full);
  stralloc_init(&target);
  stralloc_init(&key);

  dirlist_foreach(rec, dl) {
    size_t len;

    name = dirlist_name(rec);
    len = str_len(name);

    /* only bare drive-letter symlinks ("c:", "z:", ...) -- skip
     * device symlinks like "com1"/"lpt1" and anything else */
    if(len != 2 || name[1] != ':' || !((name[0] >= 'a' && name[0] <= 'z') || (name[0] >= 'A' && name[0] <= 'Z')))
      continue;

    stralloc_zero(&full);
    path_cat_sa(&full, prefix.s, prefix.len, name, len);
    stralloc_nul(&full);

    /* read the raw link target with a single readlink() rather than
     * path_realpath()/path_canonicalize() -- the latter special-cases
     * any 2-char "X:" path component (meant for a leading Windows
     * drive letter) by appending a trailing separator, which under
     * Linux causes lstat() to follow the symlink through the trailing
     * slash and makes it look like a plain directory instead of a
     * link, so "c:" itself never gets resolved to its target. */
    stralloc_zero(&target);

    if(path_readlink(full.s, &target) < 0)
      continue;

    stralloc_nul(&target);

    if(!path_isabs(target.s, target.len)) {
      stralloc resolved;

      stralloc_init(&resolved);
      path_cat_sa(&resolved, prefix.s, prefix.len, target.s, target.len);
      stralloc_nul(&resolved);
      stralloc_copy(&target, &resolved);
      stralloc_nul(&target);
      stralloc_free(&resolved);
    }

    path_canon_sa(&target);

    stralloc_zero(&key);
    stralloc_catc(&key, toupper(name[0]));
    stralloc_catc(&key, ':');
    stralloc_nul(&key);

    mounts_add(map, key.s, target.s);
    ++ret;
  }

  arena_free(&ar);

  stralloc_free(&key);
  stralloc_free(&target);
  stralloc_free(&full);
  stralloc_free(&prefix);

  return ret;
}
#endif

/* sa = arg with every symlink followed; a relative arg stays relative */
static void
pathtool_canonical(const char* arg, stralloc* sa) {
  size_t n = str_len(arg);

  if(path_isabs(arg, n)) {
    path_resolve(arg, n, sa, 0, 0, 0);
  } else {
    stralloc abs, cwd;

    stralloc_init(&abs);
    stralloc_init(&cwd);
    path_getcwd(&cwd);
    path_resolve(arg, n, &abs, 0, cwd.s, cwd.len);
    path_rel_sa(sa, abs.s, abs.len, cwd.s, cwd.len);
    stralloc_free(&abs);
    stralloc_free(&cwd);
  }
}

int
pathtool(const char* arg, stralloc* sa) {
  strlist path;
  char* str = 0;

  stralloc_init(sa);

#ifdef DEBUG_OUTPUT_
  buffer_putm_internal(buffer_2, "pathtool(\"", arg, "\")", NULL);
  buffer_putnlflush(buffer_2);
#endif

  /*#if defined(__MINGW32__) || defined(__MSYS__)
    len = str_len(arg);

    if(len >= mingw.len && stralloc_equalb(&mingw, arg, mingw.len)) {
    }
  #endif*/

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "arg: ");
  buffer_puts(buffer_2, arg);
  buffer_putnlflush(buffer_2);
#endif

  if(absolute) {
    path_resolve(arg, str_len(arg), sa, 0, 0, 0);
    stralloc_nul(sa);

#ifdef DEBUG_OUTPUT_
    buffer_puts(buffer_2, "absolute: ");
    buffer_putsa(buffer_2, sa);
    buffer_putnlflush(buffer_2);
#endif
  } else if(canonical || dereference) {
    pathtool_canonical(arg, sa);
  } else {
    stralloc_copys(sa, arg);
  }

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, ": ");
  buffer_putsa(buffer_2, sa);
  buffer_putnlflush(buffer_2);
#endif

  stralloc_nul(sa);

#if defined(__CYGWIN__) || defined(__MSYS__)
  if(path_isabs(sa->s, sa->len)) {
    stralloc tmp;
    stralloc_init(&tmp);
    pathconv(sa->s, &tmp);
    mounts_replace(mtab, &tmp, 1, false);

    stralloc_copy(sa, &tmp);
    stralloc_nul(sa);
    stralloc_free(&tmp);
  }
#endif

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "sa: ");
  buffer_putsa(buffer_2, sa);
  buffer_putnlflush(buffer_2);
#endif

#if defined(__MINGW32__) || defined(__MSYS__)
  mounts_replace(mtab, sa, format != UNX, false);

#if defined(__MINGW32__)
  if(format == UNX) {
    if(sa->len >= 2 && sa->s[1] == ':') {
      sa->s[1] = tolower(sa->s[0]);
      sa->s[0] = '/';
    }
  }
#endif
#endif

#if !WINDOWS_NATIVE && !defined(__CYGWIN__) && !defined(__MSYS__)
  mounts_replace(mtab, sa, format != UNX, false);
#endif

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "sa2: ");
  buffer_putsa(buffer_2, sa);
  buffer_putnlflush(buffer_2);
#endif

  strlist_init(&path, relative_to.sa.s ? PATHSEP_C : separator[0]);
  strlist_from_path(&path, sa->s);

  stralloc_zero(sa);

#ifdef DEBUG_OUTPUT_
  buffer_putm_internal(buffer_2, "strlist path = ", NULL);
  buffer_putsl(buffer_2, &path, " / ");
  buffer_putnlflush(buffer_2);
#endif

  if(relative_to.sa.s) {
    stralloc_nul(&path.sa);

    if(!path_isabs(path.sa.s, path.sa.len)) {
      path_abs_sa(&path.sa, path.sa.s, path.sa.len);
      path_canon_sa(&path.sa);
    }

    stralloc_nul(&relative_to.sa);

#ifdef DEBUG_OUTPUT_
    buffer_putm_internal(buffer_2, "relative(\"", path.sa.s, "\", \"", relative_to.sa.s, "\")", NULL);
    buffer_putsa(buffer_2, sa);
    buffer_putnlflush(buffer_2);
#endif

    path_rel_sa(sa, path.sa.s, path.sa.len, relative_to.sa.s, relative_to.sa.len);

  } else {
#ifdef DEBUG_OUTPUT_
    buffer_puts(buffer_2, "PATHSEP_S_MIXED: ");
    buffer_puts(buffer_2, PATHSEP_S_MIXED);
    buffer_putnlflush(buffer_2);
#endif
    strlist_join(&path, sa, separator[0]);

    /* the join drops the last separator, which is all there is of the root */
    if(!sa->len && path.sa.len)
      stralloc_catc(sa, separator[0]);
  }

  stralloc_nul(sa);

  if(str)
    free(str);

  return 1;
}

void
usage(char* av0) {
  buffer_putm_internal(buffer_1,
                       "Usage: ",
                       str_basename(av0),
                       " [OPTIONS] <path...>\n",
                       "\n",
                       "Options:\n",
                       "\n",
                       "  -h, --help             Show this help\n",
                       "  -r, --relative-to DIR  Print the resolved path relative to DIR\n",
                       "  -s, --separator SEP    Use SEP as directory separator\n",
                       "  -w, --windows          Print Windows form of path(s) (C:\\WINNT)\n",
                       "  -m, --mixed            Like --windows, but with regular slashes (C:/WINNT)\n",
                       "  -u, --unix   (default) Print Unix form of path(s) (/cygdrive/c/winnt)\n",
                       "  -a, --absolute         Output absolute path\n",
                       "  -f, --canonicalize     Canonicalize by following every symlink in\n"
                       "                         every component of the given name recursively;\n"
                       "                         all but the last component must exist\n",
                       "  -L, --dereference      Resolve symlinks\n",
                       "\n",
                       NULL);
  buffer_flush(buffer_1);
}

int
main(int argc, char* argv[]) {
  stralloc tmp;
  int c, index = 0;
  const char* rel_to = NULL;
  struct unix_longopt opts[] = {
      {"help", 0, NULL, 'h'},
      {"relative-to", 1, NULL, 'r'},
      {"separator", 1, NULL, 's'},
      {"mixed", 0, NULL, 'm'},
      {"unix", 0, NULL, 'u'},
      {"windows", 0, NULL, 'w'},
      {"absolute", 0, NULL, 'a'},
      {"canonicalize", 0, NULL, 'f'},
      {"dereference", 0, NULL, 'L'},
      {0, 0, 0, 0},
  };

  MAP_NEW(mtab);

  errmsg_iam(argv[0]);
  strlist_init(&relative_to, PATHSEP_C);

#if WINDOWS_NATIVE
  format = WIN;
#elif defined(WINDOWS) && !(defined(__CYGWIN__) || defined(__MSYS__))
  format = MIX;
#else
  format = UNX;
#endif

  for(;;) {
    c = unix_getopt_long(argc, argv, "afhr:s:muwL", opts, &index);

    if(c == -1)
      break;

    if(c == 0)
      continue;

    switch(c) {
      case 'h': usage(argv[0]); return 0;
      case 'r': rel_to = unix_optarg; break;
      case 's': separator[0] = unix_optarg[0]; break;
      case 'm': format = MIX; break;
      case 'u': format = UNX; break;
      case 'w': format = WIN; break;
      case 'a': absolute = 1; break;
      case 'f': canonical = 1; break;
      case 'L': dereference = 1; break;
      default: usage(argv[0]); return 1;
    }
  }

  stralloc_init(&tmp);
  path_getcwd(&tmp);
  stralloc_nul(&tmp);

#if defined(__CYGWIN__) || defined(__MSYS__)
  pathconv(tmp.s, &cwd);
#else
  stralloc_copy(&cwd, &tmp);
#endif

  if(separator[0] == '\0') {
    switch(format) {
      case UNX:
      case MIX: separator[0] = '/'; break;
      case WIN: separator[0] = '\\'; break;
    }
  }

  stralloc_catb(&delims, PATHSEP_S_MIXED, sizeof(PATHSEP_S_MIXED) - 1);
  stralloc_catb(&delims, separator, 1);
  stralloc_nul(&delims);

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "format: ");
  buffer_puts(buffer_2, ((const char*[]){"MIX", "UNX", "WIN"})[format]);
  buffer_putnlflush(buffer_2);
#endif

  mounts_read(mtab);

#if !WINDOWS_NATIVE && !defined(__CYGWIN__) && !defined(__MSYS__)
  wine_mounts_read(mtab);
#endif

#if defined(__MINGW32__) || defined(__MSYS__)
  mingw_prefix(&mingw);

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "mingw prefix: ");
  buffer_putsa(buffer_2, &mingw);
  buffer_putnlflush(buffer_2);
#endif

  msys_root(&msys);

  if(!mounts_replace(mtab, &msys, 1, false)) {
  }

  // mounts_add(mtab, "/", msys.s);

  if(msys.s)
    mounts_add(mtab, msys.s, "/");

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "msys root: ");
  buffer_putsa(buffer_2, &msys);
  buffer_putnlflush(buffer_2);
#endif
#endif

  if(rel_to) {
    stralloc_copys(&relative_to.sa, rel_to);
    stralloc_nul(&relative_to.sa);

    if(!path_isabs(relative_to.sa.s, relative_to.sa.len)) {
      path_abs_sa(&relative_to.sa, relative_to.sa.s, relative_to.sa.len);
      path_canon_sa(&relative_to.sa);
    }

    /*char tmpsep = separator[0];
    stralloc rel;

    stralloc_init(&rel);
    absolute = 1;

    separator[0] = PATHSEP_C;

    if(pathtool(rel_to, &rel)) {
      stralloc_copy(&relative_to.sa, &rel);
      relative_to.sep = separator[0];
    } else {
      errmsg_warnsys(str_basename(argv[0]), ": relative to", NULL);
    }*/

#ifdef DEBUG_OUTPUT_
    buffer_puts(buffer_2, "relative-to: ");
    buffer_putsa(buffer_2, &relative_to.sa);
    buffer_putnlflush(buffer_2);
#endif
    // separator[0] = tmpsep;
  }

  while(unix_optind < argc) {
    stralloc sa;
    stralloc_init(&sa);

    if(pathtool(argv[unix_optind++], &sa)) {
      if(format == WIN)
        stralloc_replacec(&sa, '/', '\\');
      else
        stralloc_replacec(&sa, '\\', '/');

      buffer_putsa(buffer_1, &sa);
      buffer_putnlflush(buffer_1);
    }
  }

  return 0;
}
