#include <sys/stat.h>

/* a libcrypto.a built against another CRT calls stat64i32, which this
   toolchain only has as _stat64i32. call it through the import pointer, as
   libcrypto itself does, else libmingwex.a adds a second definition */
extern int (*__imp__stat64i32)(const char*, struct _stat64i32*);

int
stat64i32(const char* path, struct _stat64i32* st) {
  return __imp__stat64i32(path, st);
}
