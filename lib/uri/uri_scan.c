#include "../uri.h"
#include "../scan.h"
#include "../byte.h"
#include "../str.h"
#include "../stralloc.h"
#include "../alloc.h"

static const char* const host_delim = "\r\n:,'\"/#";

static size_t
uri_scan_host(const char* x, size_t len) {
  const char* s = x;

  while(len > 0) {
    if(host_delim[byte_chr(host_delim, str_len(host_delim), *s)])
      break;
    s++;
    len--;
  }
  return (size_t)(s - x);
}

/* replaces u->location with the relative reference x[n], merged with the
   directory of the old location (only its query when x is a query) */
static void
uri_resolve(uri_t* u, const char* x, size_t n) {
  const char* base = u->location ? u->location : "/";
  size_t keep = str_chr(base, '?');
  stralloc loc;

  if(*x != '?') {
    while(keep > 0 && base[keep - 1] != '/')
      keep--;

    for(;;) {
      if(n >= 2 && byte_equal(x, 2, "./")) {
        x += 2;
        n -= 2;
      } else if(n >= 2 && byte_equal(x, 2, "..") && (n == 2 || x[2] == '/')) {
        size_t skip = n == 2 ? 2 : 3;

        x += skip;
        n -= skip;

        /* up one directory, the root stays */
        if(keep > 1) {
          keep--;

          while(keep > 0 && base[keep - 1] != '/')
            keep--;
        }
      } else {
        break;
      }
    }
  }

  stralloc_init(&loc);
  stralloc_copyb(&loc, base, keep);

  if(!keep)
    stralloc_catc(&loc, '/');

  stralloc_catb(&loc, x, n);
  stralloc_nul(&loc);

  alloc_clear(&u->location);
  u->location = loc.s;
}

size_t
uri_scan(uri_t* u, const char* x, size_t len) {
  size_t s, e, e2, e3;

  alloc_clear(&u->anchor);
  e = byte_finds(x, len, "://");

  /* a "://" inside a path or query is not a scheme */
  if(e < len && byte_chrs(x, e, "/?#", 3) < e)
    e = len;

  /* a reference relative to what u already holds: no scheme, no slash in
     front and no colon in the first segment */
  if(e == len && u->host && len > 0 && x[0] != '/') {
    size_t seg = byte_chrs(x, len, "/?#", 3);

    if(byte_chr(x, seg, ':') == seg) {
      s = byte_chrs(x, len, "#\r\n\t\"'\0", 7);

      if(s > 0)
        uri_resolve(u, x, s);

      goto anchor;
    }
  }

  if(e < len) {
    alloc_clear(&u->proto);
    u->proto = str_ndup(x, e);
    s = e + 3;
  } else {
    if(u->proto == 0)
      u->proto = str_dup("http");
    s = 0;
  }

  e = s + byte_chrs(&x[s], len - s, "/", 1);

  if(!(s == 0 && e == 0) /*&& !(e == len)*/) {
    e2 = s + byte_chr(&x[s], e - s, '@');
    u->port = 0;
    alloc_clear(&u->host);
    alloc_clear(&u->username);
    alloc_clear(&u->password);

    if(e2 < e) {
      e3 = s + byte_chr(&x[s], e2 - s, ':');

      if(e3 < e2) {
        u->password = str_ndup(&x[e3 + 1], e2 - (e3 + 1));
      }
      u->username = str_ndup(&x[s], e3 - s);
      s = e2 + 1;
    }

    e2 = s + uri_scan_host(&x[s], len - s);

    if(e2 > s) {
      u->host = str_ndup(&x[s], e2 - s);

      if(e2 < len && x[e2] == ':') {
        /* x need not be terminated, scan_ushort wants a string */
        char num[8];
        size_t n = len - (e2 + 1) < sizeof(num) - 1 ? len - (e2 + 1) : sizeof(num) - 1;

        byte_copy(num, n, &x[e2 + 1]);
        num[n] = '\0';

        if((e3 = scan_ushort(num, &u->port)) > 0)
          e2 += 1 + e3;
      }

      s = e2;
    }
  } else {
    s = e;
  }

  if(s == len) {
    alloc_clear(&u->location);
    u->location = str_dup("/");

  } else if(s < len) {
    e2 = s + byte_chrs(&x[s], len - s, "#\r\n\t\"'\0", 7);
    /*if(e2 < len && x[e2] != '#') {
    }*/
    alloc_clear(&u->location);

    if(e2 > s) {
      if(x[s] != '/') {
        stralloc loc;

        stralloc_init(&loc);
        stralloc_catc(&loc, '/');
        stralloc_catb(&loc, &x[s], e2 - s);
        stralloc_nul(&loc);
        u->location = loc.s;
      } else {
        u->location = str_ndup(&x[s], e2 - s);
      }

      s = e = e2;
    }
  }

anchor:
  if(s < len && x[s] == '#') {
    e = s + byte_chrs(&x[s], len - s, "\r\n\t\"'\0", 7);
    u->anchor = str_ndup(&x[s], e - s);
  } else {
    alloc_clear(&u->anchor);
    e = s;
  }

  if(u->port == 0 && u->proto != 0) {
    if(str_equal(u->proto, "https"))
      u->port = 443;
    else if(str_equal(u->proto, "http"))
      u->port = 80;
  }

  return e;
}
