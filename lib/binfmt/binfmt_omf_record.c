#include "../binfmt_internal.h"
#include "../omf.h"

/* the image has passed omf_check(). Gives type and contents, without the
   checksum byte, of the record at *pos and advances *pos past it. Returns 1,
   or 0 at the end of the first module (MODEND, LIBEND or end of the file) */
int
binfmt_omf_record(const binfmt_file* bf, size_t* pos, uint8* type, const uint8** body, size_t* len) {
  const uint8* x = bf->baseaddr;
  size_t n;

  if(*pos > bf->filesize || bf->filesize - *pos < 3)
    return 0;

  n = x[*pos + 1] | (size_t)x[*pos + 2] << 8;

  if(n > bf->filesize - *pos - 3)
    return 0;

  if((x[*pos] & 0xfe) == OMF_MODEND || x[*pos] == OMF_LIBEND)
    return 0;

  *type = x[*pos];
  *body = x + *pos + 3;
  *len = n ? n - 1 : 0;
  *pos += 3 + n;
  return 1;
}
