#include "../binfmt.h"
#include "../binfmt_internal.h"
#include "../byte.h"
#include "../pe.h"
#include <errno.h>

/* 0 on success, -1 (EINVAL) when pe_check() refuses the image */
int
binfmt_init_pe(binfmt_file* bf, const void* base, size_t size) {
  const uint8* opt;

  byte_zero(bf, sizeof(*bf));

  if(pe_check(base, size)) {
    errno = EINVAL;
    return -1;
  }

  bf->baseaddr = (uint8*)base;
  bf->filesize = size;
  bf->type = PE;
  opt = (const uint8*)&pe_header_coff(bf->baseaddr)[1];
  bf->bits = (opt[0] | opt[1] << 8) == PE_MAGIC_PE64 ? B64 : B32;

  if(bf->bits == B64)
    bf->base = ((const pe64_opt_header*)opt)->image_base;
  else
    bf->base = ((const pe32_opt_header*)opt)->image_base;

  bf->next_field = binfmt_pe_field;
  bf->next_directory = binfmt_pe_directory;
  bf->next_record = binfmt_coff_record;
  bf->next_aux = binfmt_coff_aux;
  bf->next_line = binfmt_coff_line;
  bf->next_section = binfmt_pe_section;
  bf->next_symbol = binfmt_pe_symbol;
  bf->next_needed = binfmt_pe_needed;
  bf->next_import = binfmt_pe_import;
  bf->next_export = binfmt_pe_export;
  return 0;
}
