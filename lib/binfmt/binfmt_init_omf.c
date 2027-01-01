#include "../binfmt_internal.h"
#include "../omf.h"
#include "../byte.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when omf_check() refuses the image */
int
binfmt_init_omf(binfmt_file* bf, const void* base, size_t size) {
  byte_zero(bf, sizeof(*bf));

  if(omf_check((void*)base, size)) {
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = OMF;
  bf->bits = B32;
  bf->next_record = binfmt_omf_records;
  bf->next_aux = binfmt_omf_aux;
  bf->next_section = binfmt_omf_section;
  bf->next_symbol = binfmt_omf_symbol;
  return 0;
}
