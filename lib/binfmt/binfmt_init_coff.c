#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when the machine is unknown, coff_check() or
   coff_check_bigobj() refuses the image or some section's raw data lies
   outside the file */
int
binfmt_init_coff(binfmt_file* bf, const void* base, size_t size) {
  binfmt_coff_symtab t;
  uint32 i;
  int bigobj;

  byte_zero(bf, sizeof(*bf));

  if(size < sizeof(coff_file_header))
    goto invalid;

  bigobj = binfmt_le(base, 4) == 0xffff0000u;

  if(bigobj ? !!coff_check_bigobj(base, size) : !!coff_check((void*)base, size))
    goto invalid;

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = COFF;
  binfmt_coff_table(bf, &t);

  switch(t.machine) {
    case COFF_FILE_MACHINE_AMD64:
    case COFF_FILE_MACHINE_ARM64:
    case COFF_FILE_MACHINE_ARM64EC:
    case COFF_FILE_MACHINE_ARM64X: bf->bits = B64; break;
    case COFF_FILE_MACHINE_I386:
    case COFF_FILE_MACHINE_ARMNT: bf->bits = B32; break;
    case COFF_FILE_MACHINE_MICROCHIP_V1:
    case COFF_FILE_MACHINE_MICROCHIP_V2:
      if(bigobj)
        goto invalid;

      bf->bits = B32;
      break;
    default: goto invalid;
  }

  for(i = 0; i < t.nsections; i++) {
    const uint8* sh = t.sections + (size_t)i * 40;
    uint32 raw = (uint32)binfmt_le(sh + 16, 4), off = (uint32)binfmt_le(sh + 20, 4);

    /* BSS (0x80) holds no raw data, the rest must lie in the file */
    if(!(binfmt_le(sh + 36, 4) & 0x80) && !(off <= size && raw <= size - off))
      goto invalid;
  }

  bf->next_field = binfmt_coff_field;
  bf->next_record = binfmt_coff_record;
  bf->next_aux = binfmt_coff_aux;
  bf->next_line = binfmt_coff_line;
  bf->next_section = binfmt_coff_section;
  bf->next_symbol = binfmt_coff_symbol;
  return 0;

invalid:
  byte_zero(bf, sizeof(*bf));
  errno = EINVAL;
  return -1;
}
