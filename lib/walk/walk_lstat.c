#include "walk_internal.h"
#include "../byte.h"

#if WINDOWS_NATIVE
#include <windows.h>
#include <errno.h>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif
#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#endif

int
walk_lstat(const char* path, struct stat* st) {
  DWORD attr = GetFileAttributesA(path);
  int r = stat(path, st);

  if(attr == INVALID_FILE_ATTRIBUTES)
    return r;

  if(attr & FILE_ATTRIBUTE_REPARSE_POINT) {
    /* a dangling link: stat() fails, but the link itself exists */
    if(r == -1) {
      byte_zero(st, sizeof(*st));
      r = 0;
    }
    st->st_mode = (st->st_mode & ~S_IFMT) | S_IFLNK;
  }
  return r;
}
#endif
