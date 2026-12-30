#include "internal.h"
#include "../utf8.h"
#include "../windoze.h"

#if WINDOWS_NATIVE
#include <windows.h>
#define lstat stat
#else
#include <unistd.h>
#include <sys/stat.h>
#endif

#if !defined(__LCC__) || defined(_WIN64)
#ifndef _stat
#define _stat stat
#endif
#endif

int
path_exists(const char* p) {
#if WINDOWS_NATIVE
  size_t len = u8s_len(p);
  wchar_t w[4096];

  if(len >= sizeof(w) / sizeof(w[0]))
    return 0;

  u8s_to_wcs(w, p, len);
  w[len] = '\0';

  return GetFileAttributesW(w) != (DWORD)-1;
#else
  struct _stat st;
  int r;
#if !(NO_ACCESS || defined(__ANDROID__))
  if(access(p, 0) == 0)
    return 1;
#endif
  /* (with NO_ACCESS the return was unconditional: every path "existed") */
  r = lstat(p, &st);

  if(r == 0)
    return 1;

  return 0;
#endif
}
