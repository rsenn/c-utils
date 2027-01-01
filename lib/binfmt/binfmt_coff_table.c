#include "../binfmt_internal.h"
#include "../coff.h"
#include "../pe.h"

/* 1 when the image has a symbol table that lies in the file */
int
binfmt_coff_table(const binfmt_file* bf, binfmt_coff_symtab* t) {
  const uint8* x = bf->baseaddr;
  uint64 off, end;

  t->fhdr = bf->type == PE ? (const uint8*)pe_header_coff(bf->baseaddr) : x;

  /* machine, then number of sections and time stamp before the table */
  off = binfmt_le(t->fhdr + 8, 4);
  t->count = (uint32)binfmt_le(t->fhdr + 12, 4);
  t->entsize = binfmt_le(t->fhdr, 2) == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18;

  if(!off || off > bf->filesize || t->count > (bf->filesize - off) / t->entsize)
    return 0;

  t->symbols = x + off;
  end = off + (uint64)t->count * t->entsize;
  t->strings = (const char*)x + end;
  t->strsize = 0;

  if(bf->filesize - end >= 4) {
    t->strsize = (uint32)binfmt_le(x + end, 4);

    if(t->strsize > bf->filesize - end)
      t->strsize = (uint32)(bf->filesize - end);
  }

  return 1;
}
