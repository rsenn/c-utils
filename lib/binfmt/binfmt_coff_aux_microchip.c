#include "../binfmt_internal.h"
#include "../byte.h"
#include "../coff.h"

/* the auxiliary entry of a Microchip .file or section symbol, the record has
   one at least */
int
binfmt_coff_aux_microchip(const binfmt_coff_symtab* t, const binfmt_record* r,
                          size_t* cursor, binfmt_field* f) {
  static const binfmt_member file[] = {{"file_name", 0, 4}, {"line_number_included", 4, 4},
                                       {"flags", 8, 1}};
  static const binfmt_member section[] = {{"length", 0, 4}, {"number_of_relocations", 4, 2},
                                          {"number_of_line_numbers", 6, 2}};
  const uint8* aux = t->symbols + (r->number + 1) * t->entsize;
  size_t i = *cursor;

  if(r->type != COFF_C_FILE && r->type != COFF_C_SECTION)
    return 0;

  if(!binfmt_field_read(aux, r->type == COFF_C_FILE ? file : section, 3, "aux", &i, f))
    return 0;

  /* the name of a file is an offset into the string table */
  if(r->type == COFF_C_FILE && *cursor == 0 && f->value < t->strsize) {
    f->str.str = t->strings + f->value;
    f->str.len = byte_chr(f->str.str, t->strsize - f->value, '\0');
  }

  ++*cursor;
  return 1;
}
