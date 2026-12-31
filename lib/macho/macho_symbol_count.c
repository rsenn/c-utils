#include "../macho.h"

/* the image has passed macho_check(), 0 when there is no symbol table */
size_t
macho_symbol_count(const void* base) {
  const macho_load_command* table = macho_find_command(base, MACHO_LC_SYMTAB);

  return table ? ((const macho_symtab_command*)table)->nsyms : 0;
}
