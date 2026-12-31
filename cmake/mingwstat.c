#include <sys/stat.h>

/* a libcrypto.a built against another CRT calls stat64i32 or stat32, which
   this toolchain only has with a leading underscore. call them through the
   import pointer, as libcrypto itself does, else libmingwex.a adds a second
   definition */
#ifdef _WIN64
extern int (*imp_stat)(const char*, struct _stat64i32*) __asm__("__imp__stat64i32");

int
stat64i32(const char* path, struct _stat64i32* st) {
  return imp_stat(path, st);
}
#else
extern int (*imp_stat)(const char*, struct _stat32*) __asm__("__imp___stat32");

int
stat32(const char* path, struct _stat32* st) {
  return imp_stat(path, st);
}
#endif
