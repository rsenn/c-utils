#include "../binfmt.h"
#include "../mmap.h"
#include <errno.h>

/* 0 on success, -1 when the file cannot be mapped or binfmt_init() fails */
int
binfmt_open(binfmt_file* bf, const char* filename) {
  const char* x;
  size_t n;

  if(!(x = mmap_private(filename, &n))) {
    bf->baseaddr = 0;
    return -1;
  }

  if(binfmt_init(bf, x, n)) {
    mmap_unmap(x, n);
    errno = EINVAL;
    return -1;
  }

  return 0;
}
