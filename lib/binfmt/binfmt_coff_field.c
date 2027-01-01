#include "../binfmt_internal.h"
#include "../coff.h"

/* the file header, classic or bigobj, and the optional header of Microchip */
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
  static const binfmt_member bigobj[] = {
      BINFMT_MEMBER(coff_bigobj_header, version),
      BINFMT_MEMBER(coff_bigobj_header, machine),
      BINFMT_MEMBER(coff_bigobj_header, time_date_stamp),
      BINFMT_MEMBER(coff_bigobj_header, size_of_data),
      BINFMT_MEMBER(coff_bigobj_header, flags),
      BINFMT_MEMBER(coff_bigobj_header, number_of_sections),
      BINFMT_MEMBER(coff_bigobj_header, pointer_to_symbol_table),
      BINFMT_MEMBER(coff_bigobj_header, number_of_symbols),
  };
  static const binfmt_member opt[] = {
      BINFMT_MEMBER(coff_opt_header_microchip, magic),
      BINFMT_MEMBER(coff_opt_header_microchip, vstamp),
      BINFMT_MEMBER(coff_opt_header_microchip, proc_type),
      BINFMT_MEMBER(coff_opt_header_microchip, rom_width_bits),
      BINFMT_MEMBER(coff_opt_header_microchip, ram_width_bits),
  };
  /* the old format has a 16 bit version stamp */
  static const binfmt_member opt_v1[] = {
      {"magic", 0, 2}, {"vstamp", 2, 2}, {"proc_type", 4, 4},
      {"rom_width_bits", 8, 4}, {"ram_width_bits", 12, 4},
  };
  binfmt_coff_symtab t;
  size_t i = *cursor;

  binfmt_coff_table(bf, &t);

  if(t.bigobj) {
    if(!binfmt_field_read(t.fhdr, bigobj, sizeof(bigobj) / sizeof(*bigobj), "file", &i, f))
      return 0;
  } else if(!binfmt_field_read(t.fhdr, file, sizeof(file) / sizeof(*file), "file", &i, f)) {
    int v1 = t.machine == COFF_FILE_MACHINE_MICROCHIP_V1;
    size_t size = v1 ? 16 : sizeof(coff_opt_header_microchip);
    const uint8* o = t.fhdr + sizeof(coff_file_header);

    if(!t.microchip || binfmt_le(t.fhdr + 16, 2) < size ||
       bf->filesize - sizeof(coff_file_header) < size ||
       binfmt_le(o, 2) != COFF_OPT_MAGIC_MICROCHIP_V1)
      return 0;

    if(!binfmt_field_read(o, v1 ? opt_v1 : opt, sizeof(opt) / sizeof(*opt), "optional", &i, f))
      return 0;
  }

  ++*cursor;
  return 1;
}
