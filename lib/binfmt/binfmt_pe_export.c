#include "../binfmt_internal.h"
#include "../pe.h"
#include "../byte.h"

/* file offset of a table of count entries of size bytes at rva, -1 when it
   does not lie inside the file */
static int64
table(const binfmt_file* bf, uint32 rva, uint32 count, unsigned size) {
  int64 off = pe_rva2offset(bf->baseaddr, rva);

  if(off < 0 || (uint64)off > bf->filesize || (uint64)count * size > bf->filesize - (uint64)off)
    return -1;

  return off;
}

/* the image has passed pe_check(), reads the named exports. value is the
   address including the image base; a forwarder to another DLL has value 0
   and the flag BINFMT_UNDEF. exports by ordinal only are not listed */
int
binfmt_pe_export(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  const uint8* opt = (const uint8*)&pe_header_coff(bf->baseaddr)[1];
  const pe_data_directory* dir;
  const pe_section_header* sec;
  pe_export_directory ed;
  uint32 num, dirrva, dirsize;
  uint16 nsec;
  int64 at, names, ords, funcs;

  dir = pe_get_datadir(bf->baseaddr, &num);

  if(num <= PE_DIRECTORY_ENTRY_EXPORT || !(dirrva = dir[PE_DIRECTORY_ENTRY_EXPORT].virtual_address))
    return 0;

  dirsize = dir[PE_DIRECTORY_ENTRY_EXPORT].size;

  if((at = table(bf, dirrva, 1, sizeof(ed))) < 0)
    return 0;

  byte_copy(&ed, sizeof(ed), x + at);

  if((names = table(bf, ed.address_of_names, ed.number_of_names, 4)) < 0 ||
     (ords = table(bf, ed.address_of_name_ordinals, ed.number_of_names, 2)) < 0 ||
     (funcs = table(bf, ed.address_of_functions, ed.number_of_functions, 4)) < 0)
    return 0;

  sec = pe_header_sections(bf->baseaddr, &nsec);

  while(*cursor < ed.number_of_names) {
    size_t i = (*cursor)++, room, len;
    uint32 namerva, rva, chars;
    uint16 ord;
    int64 no;
    int n;

    byte_copy(&namerva, 4, x + names + i * 4);
    byte_copy(&ord, 2, x + ords + i * 2);

    if(ord >= ed.number_of_functions)
      continue;

    if((no = pe_rva2offset(bf->baseaddr, namerva)) < 0 || (uint64)no >= bf->filesize)
      continue;

    room = bf->filesize - (size_t)no;

    if((len = byte_chr(x + no, room, '\0')) == room)
      continue;

    byte_copy(&rva, 4, x + funcs + ord * 4);

    s->name.str = (const char*)x + no;
    s->name.len = len;
    s->size = 0;
    s->secflags = 0;
    s->section = 0;
    s->ordinal = ed.base + ord;

    if(rva >= dirrva && rva - dirrva < dirsize) {
      s->value = 0;
      s->flags = BINFMT_GLOBAL | BINFMT_UNDEF;
      return 1;
    }

    s->value = (bf->bits == B64 ? ((const pe64_opt_header*)opt)->image_base
                                : ((const pe32_opt_header*)opt)->image_base) + rva;

    if((n = pe_rva2section(bf->baseaddr, rva)) >= 0 && n < nsec) {
      chars = sec[n].characteristics;

      if(chars & 0x40000000)
        s->secflags |= BINFMT_R;
      if(chars & 0x80000000)
        s->secflags |= BINFMT_W;
      if(chars & 0x20000000)
        s->secflags |= BINFMT_X;
      if(chars & 0x00000080)
        s->secflags |= BINFMT_BSS;
    }

    s->flags = BINFMT_GLOBAL | (s->secflags & BINFMT_X ? BINFMT_FUNC : BINFMT_OBJECT);
    return 1;
  }

  return 0;
}
