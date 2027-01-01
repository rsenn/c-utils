#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"

/* the image has passed pe_check(), one name per import descriptor */
int
binfmt_pe_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  const uint8* x = bf->baseaddr;
  const pe_data_directory* dir;
  uint32 num, fields[5];
  int64 off, no;
  uint64 at;
  size_t n, room;

  dir = pe_get_datadir(bf->baseaddr, &num);

  if(num <= PE_DIRECTORY_ENTRY_IMPORT || !dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address)
    return 0;

  if((off = pe_rva2offset(bf->baseaddr, dir[PE_DIRECTORY_ENTRY_IMPORT].virtual_address)) < 0)
    return 0;

  at = (uint64)off + (uint64)*cursor * sizeof(fields);

  if(at + sizeof(fields) > bf->filesize)
    return 0;

  /* the descriptor may be unaligned */
  byte_copy(fields, sizeof(fields), x + at);

  if(!fields[0] && !fields[3] && !fields[4])
    return 0;

  if((no = pe_rva2offset(bf->baseaddr, fields[3])) < 0 || (uint64)no >= bf->filesize)
    return 0;

  room = bf->filesize - (size_t)no;

  if((n = byte_chr(x + no, room, '\0')) == room)
    return 0;

  *lib = (const char*)x + no;
  *len = n;
  ++*cursor;
  return 1;
}
