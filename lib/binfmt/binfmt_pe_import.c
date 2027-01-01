#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"
#include "../uint32.h"

/* the image has passed pe_check(), reads the import descriptors
   imports use original_first_thunk, or first_thunk when it is 0
   *cursor packs the descriptor index in the high 32 bits and the index
   of the next thunk entry in the low 32 bits */
int
binfmt_pe_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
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

  {
    uint64 d = *cursor >> 32;
    uint64 j = *cursor & 0xffffffff;

    while(1) {
      const uint8* p = x + off + d * sizeof(pe_import_descriptor);
      uint64 no;
      uint32 name_rva, first_thunk, orig_thunk;
      const uint8* dll;
      size_t dll_len;
      uint64 t, k;
      unsigned tsize;

      if(p + sizeof(pe_import_descriptor) > x + bf->filesize)
        return 0;

      /* the descriptor may be unaligned */
      byte_copy(&orig_thunk, 4, p);
      byte_copy(&name_rva, 4, p + 12);
      byte_copy(&first_thunk, 4, p + 16);

      if(orig_thunk == 0 && first_thunk == 0 && name_rva == 0)
        return 0;  /* the zero descriptor ends the table */

      no = pe_rva2offset(bf->baseaddr, name_rva);
      if(no < 0 || (uint64)no >= bf->filesize)
        return 0;

      dll = x + no;
      dll_len = byte_chr(dll, bf->filesize - (size_t)no, '\0');
      if(dll_len == bf->filesize - (size_t)no || dll_len == 0)
        return 0;

      orig_thunk = orig_thunk ? orig_thunk : first_thunk;

      if(!orig_thunk) {
        d += 1;
        j = 0;
        continue;
      }

      t = pe_rva2offset(bf->baseaddr, orig_thunk);
      if(t < 0 || (uint64)t >= bf->filesize)
        return 0;

      tsize = bf->bits == B64 ? 8 : 4;

      for(k = j;; k++) {
        const uint8* q = x + t + k * tsize;
        uint64 entry;

        if(q + tsize > x + bf->filesize)
          return 0;

        /* the table may be 4-byte entries, zero the rest of the uint64 */
        entry = 0;
        byte_copy(&entry, tsize, q);

        if(entry == 0) {
          d += 1;
          j = 0;
          break;
        }

        if(k == 0xffffffff)
          return 0;  /* more than 2^32 thunks, the cursor cannot hold it */

        *cursor = (d << 32) | (k + 1);

        if(entry >> (bf->bits == B64 ? 63 : 31)) {
          imp->ordinal = (unsigned)(entry & 0x7fffffff);
          imp->name.str = "";
          imp->name.len = 0;
        } else {
          uint64 n = pe_rva2offset(bf->baseaddr, (uint32)entry);
          const char* name;
          size_t l;

          if(n < 0 || (uint64)n + 2 >= bf->filesize)
            return 0;

          name = (const char*)x + n + 2;
          l = byte_chr(name, bf->filesize - (size_t)n - 2, '\0');
          if(l == bf->filesize - (size_t)n - 2)
            return 0;

          imp->ordinal = 0;
          imp->name.str = name;
          imp->name.len = l;
        }

        imp->lib.str = (const char*)dll;
        imp->lib.len = dll_len;
        return 1;
      }
    }
  }
}
