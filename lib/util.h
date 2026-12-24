#ifndef UTIL_H
#define UTIL_H 1

#define countof(arr) (sizeof((arr)) / sizeof((arr)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) >= (b) ? (a) : (b))

/* not [[constructor]]: C23 compilers ignore it without the gnu:: prefix */
#define CTOR __attribute__((constructor))
#define VISIBLE __attribute__((visibility("default")))
#define HIDDEN __attribute__((visibility("hidden")))

#endif /* defined UTIL_H */
