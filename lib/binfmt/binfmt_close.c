#include "../binfmt.h"
#include "../byte.h"
#include "../mmap.h"

/* only for a file from binfmt_open(), a second call does nothing */
void
binfmt_close(binfmt_file* bf) {
  if(bf->baseaddr)
    mmap_unmap((const char*)bf->baseaddr, bf->filesize);

  byte_zero(bf, sizeof(*bf));
}
