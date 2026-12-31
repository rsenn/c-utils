#include "../macho.h"
#include "../str.h"
#include "../uint32.h"

/* the image has passed macho_check(), fills out with the symbol at index
   and returns 1, returns 0 past the last */
int
macho_get_symbol(const void* base, size_t index, macho_symbol_rec* out) {
  const macho_load_command* table = macho_find_command(base, MACHO_LC_SYMTAB);
  const macho_symtab_command* symtab;
  const uint8* symbol;
  const char* strings;
  size_t strx;

  if(table == NULL || index >= ((const macho_symtab_command*)table)->nsyms)
    return 0;

  symtab = (const macho_symtab_command*)table;
  strings = (const char*)base + symtab->stroff;
  symbol = (const uint8*)base + symtab->symoff;

  if(macho_bits(base) == 64) {
    const macho_nlist_64* e = (const macho_nlist_64*)symbol + index;

    strx = e->n_strx;
    out->type = e->n_type;
    out->sect = e->n_sect;
    out->desc = e->n_desc;
    out->value = e->n_value;
  } else {
    const macho_nlist* e = (const macho_nlist*)symbol + index;

    strx = e->n_strx;
    out->type = e->n_type;
    out->sect = e->n_sect;
    out->desc = e->n_desc;
    out->value = e->n_value;
  }

  out->name.str = strings + strx;
  out->name.len = str_len(strings + strx);
  return 1;
}
