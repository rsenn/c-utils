#include "../binfmt_internal.h"
#include "../byte.h"
#include "../coff.h"

/* the members of the auxiliary entries that follow the record, the layout
   depends on the symbol */
int
binfmt_coff_aux(const binfmt_file* bf, const binfmt_record* r, size_t* cursor, binfmt_field* f) {
  static const binfmt_member bfef[] = {{"source_line_number", 4, 2}, {"pointer_to_next_function", 12, 4}};
  static const binfmt_member func[] = {{"tag_index", 0, 4}, {"code_size", 4, 4},
                                       {"pointer_to_line_number", 8, 4}, {"pointer_to_next_function", 12, 4}};
  static const binfmt_member weak[] = {{"tag_index", 0, 4}, {"characteristics", 4, 4}};
  static const binfmt_member section[] = {{"length", 0, 4}, {"number_of_relocations", 4, 2},
                                          {"number_of_line_numbers", 6, 2}, {"check_sum", 8, 4},
                                          {"number", 12, 2}, {"selection", 14, 1}};
  const binfmt_member* m;
  binfmt_coff_symtab t;
  const uint8 *e, *aux;
  unsigned type, naux;
  size_t i = *cursor, n;

  if(!binfmt_coff_table(bf, &t) || r->number >= t.count)
    return 0;

  e = t.symbols + r->number * t.entsize;
  naux = r->naux;

  if(!naux)
    return 0;

  if(t.microchip)
    return binfmt_coff_aux_microchip(&t, r, cursor, f);

  aux = e + t.entsize;

  if(r->type == COFF_C_FILE) {
    if(i)
      return 0;

    f->group = "aux";
    f->name = "file_name";
    f->value = 0;
    f->size = naux * t.entsize;
    f->str.str = (const char*)aux;
    f->str.len = byte_chr(f->str.str, f->size, '\0');
    ++*cursor;
    return 1;
  }

  type = (unsigned)binfmt_le(e + (t.bigobj ? 16 : 14), 2);

  if(r->name.len == 3 && (byte_equal(r->name.str, 3, ".bf") || byte_equal(r->name.str, 3, ".ef"))) {
    m = bfef;
    n = sizeof(bfef) / sizeof(*bfef);
  } else if((type & 0x20) && r->section && r->type == COFF_C_EXT) {
    m = func;
    n = sizeof(func) / sizeof(*func);
  } else if(r->type == COFF_C_ALIAS || (r->type == COFF_C_EXT && !r->section && !r->value)) {
    m = weak;
    n = sizeof(weak) / sizeof(*weak);
  } else if(r->type == COFF_C_STATIC) {
    m = section;
    n = sizeof(section) / sizeof(*section);
  } else
    return 0;

  if(!binfmt_field_read(aux, m, n, "aux", &i, f))
    return 0;

  ++*cursor;
  return 1;
}
