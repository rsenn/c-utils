#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"

/* the image has passed pe_check(), imports use original_first_thunk, or
   first_thunk when it is 0. *cursor holds the descriptor index in its upper
   half and the thunk index in its lower half, so it works with a 32 bit
   size_t too */
int
binfmt_pe_import(const binfmt_file* bf, size_t* cursor, binfmt_import* imp) {
  const uint8* x = bf->baseaddr;
  const pe_data_directory* dir;
  uint32 num, fields[5];
  int64 off, no, t, n;
  unsigned half = sizeof(size_t) * 4, tsize = bf->bits == B64 ? 8 : 4;
  size_t mask = ((size_t)1 << half) - 1;
  size_t d = *cursor >> half, j = *cursor & mask;

  dir = pe_get_datadir(bf->baseaddr, &num);

  if(num <= PE_DIRECTORY_ENTRY_IMPORT || !dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address)
    return 0;

  if((off = pe_rva2offset(bf->baseaddr, dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address)) < 0)
    return 0;

  for(; d < mask; d++, j = 0) {
    uint64 at = (uint64)off + (uint64)d * sizeof(fields), entry = 0;
    size_t dll_len, len, room;
    const char* dll;

    if(at + sizeof(fields) > bf->filesize)
      return 0;

    /* the descriptor may be unaligned: original_first_thunk, time stamp,
       forwarder chain, name, first_thunk */
    byte_copy(fields, sizeof(fields), x + at);

    if(!fields[0] && !fields[3] && !fields[4])
      return 0;

    if((no = pe_rva2offset(bf->baseaddr, fields[3])) < 0 || (uint64)no >= bf->filesize)
      return 0;

    dll = (const char*)x + no;
    room = bf->filesize - (size_t)no;

    if((dll_len = byte_chr(dll, room, '\0')) == room)
      return 0;

    if((t = pe_rva2offset(bf->baseaddr, fields[0] ? fields[0] : fields[4])) < 0)
      continue;

    at = (uint64)t + (uint64)j * tsize;

    if(j >= mask || at + tsize > bf->filesize)
      continue;

    byte_copy(&entry, tsize, x + at);

    if(!entry)
      continue;

    if(entry >> (tsize * 8 - 1)) {
      imp->ordinal = (unsigned)(entry & 0xffff);
      imp->hint = 0;
      imp->name.str = "";
      imp->name.len = 0;
    } else {
      if((n = pe_rva2offset(bf->baseaddr, (uint32)entry)) < 0 || (uint64)n + 2 >= bf->filesize)
        return 0;

      /* a 16 bit hint precedes the name */
      room = bf->filesize - (size_t)n - 2;

      if((len = byte_chr(x + n + 2, room, '\0')) == room)
        return 0;

      imp->ordinal = 0;
      imp->hint = x[n] | x[n + 1] << 8;
      imp->name.str = (const char*)x + n + 2;
      imp->name.len = len;
    }

    imp->lib.str = dll;
    imp->lib.len = dll_len;
    *cursor = (d << half) | (j + 1);
    return 1;
  }

  return 0;
}
