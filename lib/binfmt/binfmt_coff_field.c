#include "../binfmt_internal.h"
#include "../coff.h"

/* the file header and, when it is one of Microchip, the optional header */
int
binfmt_coff_field(const binfmt_file* bf, size_t* cursor, binfmt_field* f) {
  static const binfmt_member file[] = {
      BINFMT_MEMBER(coff_file_header, machine),
      BINFMT_MEMBER(coff_file_header, number_of_sections),
      BINFMT_MEMBER(coff_file_header, time_date_stamp),
      BINFMT_MEMBER(coff_file_header, pointer_to_symbol_table),
      BINFMT_MEMBER(coff_file_header, number_of_symbols),
      BINFMT_MEMBER(coff_file_header, size_of_optional_header),
      BINFMT_MEMBER(coff_file_header, characteristics),
  };
  static const binfmt_member opt[] = {
      BINFMT_MEMBER(coff_opt_header_microchip, magic),
      BINFMT_MEMBER(coff_opt_header_microchip, vstamp),
      BINFMT_MEMBER(coff_opt_header_microchip, proc_type),
      BINFMT_MEMBER(coff_opt_header_microchip, rom_width_bits),
      BINFMT_MEMBER(coff_opt_header_microchip, ram_width_bits),
  };
  const uint8* x = bf->baseaddr;
  size_t i = *cursor;

  if(!binfmt_field_read(x, file, sizeof(file) / sizeof(*file), "file", &i, f)) {
    const coff_file_header* h = (const coff_file_header*)x;
    const uint8* o = x + sizeof(*h);

    if(h->size_of_optional_header < sizeof(coff_opt_header_microchip) ||
       bf->filesize - sizeof(*h) < sizeof(coff_opt_header_microchip) ||
       (o[0] | o[1] << 8) != COFF_OPT_MAGIC_MICROCHIP_V1)
      return 0;

    if(!binfmt_field_read(o, opt, sizeof(opt) / sizeof(*opt), "optional", &i, f))
      return 0;
  }

  ++*cursor;
  return 1;
}
