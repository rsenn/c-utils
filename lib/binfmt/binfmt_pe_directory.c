#include "../binfmt_internal.h"
#include "../pe.h"
#include "../str.h"

/* the image has passed pe_check(). addr includes the image base, offset and
   filesize are 0 when the bytes are not in the file. The address of the
   certificate table is a file offset */
int
binfmt_pe_directory(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  const pe_coff_header* coff = pe_header_coff(bf->baseaddr);
  unsigned fixed = bf->bits == B64 ? 112 : 96, n;
  const pe_data_directory* dir;
  const char* name;
  uint32 num, rva;
  int64 off;

  dir = pe_get_datadir(bf->baseaddr, &num);

  /* what the optional header has room for */
  n = (coff->size_of_optional_header - fixed) / sizeof(*dir);

  if(num < n)
    n = num;

  if(n > PE_NUMBEROF_DIRECTORY_ENTRIES)
    n = PE_NUMBEROF_DIRECTORY_ENTRIES;

  if(*cursor >= n)
    return 0;

  dir += *cursor;
  name = pe_datadir_name((int)*cursor);
  s->name.str = name ? name : "";
  s->name.len = str_len(s->name.str);
  s->index = (unsigned)++*cursor;
  s->flags = 0;
  s->size = dir->size;
  rva = dir->virtual_address;
  s->addr = rva ? bf->base + rva : 0;
  off = !rva ? -1 : *cursor == PE_DIRECTORY_ENTRY_SECURITY + 1 ? (int64)rva : pe_rva2offset(bf->baseaddr, rva);

  if(off < 0 || (uint64)off > bf->filesize || s->size > bf->filesize - (uint64)off) {
    s->offset = 0;
    s->filesize = 0;
  } else {
    s->offset = (uint64)off;
    s->filesize = s->size;
  }

  return 1;
}
