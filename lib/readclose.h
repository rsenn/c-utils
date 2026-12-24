#ifndef READCLOSE_H
#define READCLOSE_H

/* for ssize_t */
#include <sys/types.h>

#include "stralloc.h"
#include "uint64.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef OPEN_H
ssize_t readclose_append(int64 fd, stralloc* buf, size_t initlen);
ssize_t readclose(int64 fd, stralloc* buf, size_t initlen);
#endif

#ifdef __cplusplus
}
#endif

#endif
