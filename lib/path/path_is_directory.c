#include "internal.h"
#include "../windoze.h"

#include <sys/stat.h>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#if WINDOWS_NATIVE
#include <windows.h>
#define lstat stat
#endif

#if !defined(__LCC__) || defined(_WIN64)
#ifndef _stat
#define _stat stat
#endif
#endif

int
path_is_directory(const char* p) {
#if WINDOWS_NATIVE
  size_t len = u8s_len(p);
  wchar_t w[4096];
  DWORD a;

  if(len >= sizeof(w) / sizeof(w[0]))
    return 0;

  u8s_to_wcs(w, p, len);
  w[len] = '\0';

  a = GetFileAttributesW(w);

  return a != (DWORD)-1 && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
  struct _stat st;
  int r;

  if((r = lstat(p, &st) == 0))

    if(S_ISDIR(st.st_mode))
      return 1;

  return 0;
#endif
}
