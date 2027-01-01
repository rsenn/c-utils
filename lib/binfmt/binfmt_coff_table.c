#include "../binfmt_internal.h"
#include "../coff.h"
#include "../pe.h"

/* the headers of a classic, Microchip or bigobj COFF image, or of the COFF
   header inside a PE. returns 1 when the symbol table lies in the file */
int
binfmt_coff_table(const binfmt_file* bf, binfmt_coff_symtab* t) {
  const uint8* x = bf->baseaddr;
  uint64 off, end;
  uint32 count;

  t->fhdr = bf->type == PE ? (const uint8*)pe_header_coff(bf->baseaddr) : x;
  t->bigobj = bf->type == COFF && bf->filesize >= sizeof(coff_bigobj_header) &&
              binfmt_le(x, 4) == 0xffff0000u;
  t->shift = 0;

  if(t->bigobj) {
    t->machine = (unsigned)binfmt_le(x + 6, 2);
    t->sections = x + sizeof(coff_bigobj_header);
    t->nsections = (uint32)binfmt_le(x + 44, 4);
    off = binfmt_le(x + 48, 4);
    count = (uint32)binfmt_le(x + 52, 4);
  } else {
    t->machine = (unsigned)binfmt_le(t->fhdr, 2);
    t->sections = t->fhdr + 20 + binfmt_le(t->fhdr + 16, 2);
    t->nsections = (uint32)binfmt_le(t->fhdr + 2, 2);
    off = binfmt_le(t->fhdr + 8, 4);
    count = (uint32)binfmt_le(t->fhdr + 12, 4);
  }

  t->microchip = t->machine == COFF_FILE_MACHINE_MICROCHIP_V1 ||
                 t->machine == COFF_FILE_MACHINE_MICROCHIP_V2;
  t->entsize = t->bigobj || t->machine == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18;

  /* the optional header of Microchip has the width of the program words, only
     PIC18 (8) counts them in bytes */
  if(t->microchip) {
    unsigned at = t->machine == COFF_FILE_MACHINE_MICROCHIP_V1 ? 8 : 10;

    if(binfmt_le(t->fhdr + 16, 2) >= at + 8 && bf->filesize >= 20 + at + 4)
      t->shift = binfmt_le(t->fhdr + 20 + at, 4) != 8;
  }

  t->symbols = x;
  t->strings = "";
  t->count = 0;
  t->strsize = 0;

  if(!off || off > bf->filesize || count > (bf->filesize - off) / t->entsize)
    return 0;

  t->symbols = x + off;
  t->count = count;
  end = off + (uint64)count * t->entsize;
  t->strings = (const char*)x + end;

  if(bf->filesize - end >= 4) {
    t->strsize = (uint32)binfmt_le(x + end, 4);

    if(t->strsize > bf->filesize - end)
      t->strsize = (uint32)(bf->filesize - end);
  }

  return 1;
}
