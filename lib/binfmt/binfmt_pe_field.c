#include "../binfmt_internal.h"
#include "../byte.h"
#include "../pe.h"
#include "../str.h"

#define OPT(type) \
  { \
    BINFMT_MEMBER(type, magic), BINFMT_MEMBER(type, major_linker_version), \
        BINFMT_MEMBER(type, minor_linker_version), \
        BINFMT_MEMBER(type, size_of_code), \
        BINFMT_MEMBER(type, size_of_initialized_data), \
        BINFMT_MEMBER(type, size_of_uninitialized_data), \
        BINFMT_MEMBER(type, address_of_entry_point), \
        BINFMT_MEMBER(type, base_of_code), BINFMT_MEMBER(type, image_base), \
        BINFMT_MEMBER(type, section_alignment), \
        BINFMT_MEMBER(type, file_alignment), \
        BINFMT_MEMBER(type, major_operating_system_version), \
        BINFMT_MEMBER(type, minor_operating_system_version), \
        BINFMT_MEMBER(type, major_image_version), \
        BINFMT_MEMBER(type, minor_image_version), \
        BINFMT_MEMBER(type, major_subsystem_version), \
        BINFMT_MEMBER(type, minor_subsystem_version), \
        BINFMT_MEMBER(type, reserved1), BINFMT_MEMBER(type, size_of_image), \
        BINFMT_MEMBER(type, size_of_headers), BINFMT_MEMBER(type, checksum), \
        BINFMT_MEMBER(type, subsystem), \
        BINFMT_MEMBER(type, dll_characteristics), \
        BINFMT_MEMBER(type, size_of_stack_reserve), \
        BINFMT_MEMBER(type, size_of_stack_commit), \
        BINFMT_MEMBER(type, size_of_heap_reserve), \
        BINFMT_MEMBER(type, size_of_heap_commit), \
        BINFMT_MEMBER(type, loader_flags), \
        BINFMT_MEMBER(type, number_of_rva_and_sizes) \
  }

/* the file header, the optional header and the export directory */
int
binfmt_pe_field(const binfmt_file* bf, size_t* cursor, binfmt_field* f) {
  static const binfmt_member file[] = {
      BINFMT_MEMBER(pe_coff_header, machine),
      BINFMT_MEMBER(pe_coff_header, number_of_sections),
      BINFMT_MEMBER(pe_coff_header, time_date_stamp),
      BINFMT_MEMBER(pe_coff_header, pointer_to_symbol_table),
      BINFMT_MEMBER(pe_coff_header, number_of_symbols),
      BINFMT_MEMBER(pe_coff_header, size_of_optional_header),
      BINFMT_MEMBER(pe_coff_header, characteristics),
  };
  static const binfmt_member o32[] = OPT(pe32_opt_header), o64[] = OPT(pe64_opt_header);
  static const binfmt_member export[] = {
      BINFMT_MEMBER(pe_export_directory, characteristics),
      BINFMT_MEMBER(pe_export_directory, time_date_stamp),
      BINFMT_MEMBER(pe_export_directory, major_version),
      BINFMT_MEMBER(pe_export_directory, minor_version),
      BINFMT_MEMBER(pe_export_directory, name),
      BINFMT_MEMBER(pe_export_directory, base),
      BINFMT_MEMBER(pe_export_directory, number_of_functions),
      BINFMT_MEMBER(pe_export_directory, number_of_names),
      BINFMT_MEMBER(pe_export_directory, address_of_functions),
      BINFMT_MEMBER(pe_export_directory, address_of_names),
      BINFMT_MEMBER(pe_export_directory, address_of_name_ordinals),
  };
  const pe_coff_header* coff = pe_header_coff(bf->baseaddr);
  size_t i = *cursor;

  if(!binfmt_field_read((const uint8*)coff, file, sizeof(file) / sizeof(*file), "file", &i, f) &&
     !binfmt_field_read((const uint8*)&coff[1], bf->bits == B64 ? o64 : o32,
                        sizeof(o32) / sizeof(*o32), "optional", &i, f)) {
    size_t dircur = 0;
    binfmt_section dir;

    /* the export directory is the first one */
    if(binfmt_pe_directory(bf, &dircur, &dir) != 1 || dir.filesize < sizeof(pe_export_directory))
      return 0;

    if(!binfmt_field_read(bf->baseaddr + dir.offset, export, sizeof(export) / sizeof(*export),
                          "export", &i, f))
      return 0;

    if(str_equal(f->name, "name")) {
      int64 off = pe_rva2offset(bf->baseaddr, (uint32)f->value);

      if(off >= 0 && (uint64)off < bf->filesize) {
        f->str.str = (const char*)bf->baseaddr + off;
        f->str.len = byte_chr(f->str.str, bf->filesize - (size_t)off, '\0');
      }
    }
  }

  ++*cursor;
  return 1;
}
