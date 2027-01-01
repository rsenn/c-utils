#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"
#include "../uint32.h"

/* the image has passed pe_check(), the import directory must be inside the
   file: it is the list of the names of the import descriptors */
int
binfmt_pe_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  const uint8* x = bf->baseaddr;
  const pe_data_directory* dir;
  uint32 num;
  uint64 off;

  dir = pe_get_datadir(bf->baseaddr, &num);

  if(num <= PE_DIRECTORY_ENTRY_IMPORT || !dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address)
    return 0;

  off = pe_rva2offset(bf->baseaddr, dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address);
  if(off < 0 || (uint64)off >= bf->filesize)
    return 0;

  while(1) {
    const uint8* p = x + off + (uint64)(*cursor) * sizeof(pe_import_descriptor);
    uint64 no;
    uint32 name_rva, first_thunk, orig_thunk;

    if(p + sizeof(pe_import_descriptor) > x + bf->filesize)
      return 0;

    /* the descriptor may be unaligned */
    byte_copy(&orig_thunk, 4, p);
    byte_copy(&name_rva, 4, p + 12);
    byte_copy(&first_thunk, 4, p + 16);

    ++*cursor;

    if(orig_thunk == 0 && first_thunk == 0 && name_rva == 0)
      return 0;

    no = pe_rva2offset(bf->baseaddr, name_rva);
    if(no < 0 || (uint64)no >= bf->filesize)
      return 0;

    {
      size_t l = byte_chr(x + no, bf->filesize - (size_t)no, '\0');

      if(l == bf->filesize - (size_t)no)
        return 0;

      if(l == 0)
        continue;  /* an empty name: treat it as the end of the table */

      *lib = (const char*)x + no;
      *len = l;
      return 1;
    }
  }
}
