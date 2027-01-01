#include "../binfmt_internal.h"
#include "../macho.h"

/* export reader of Mach-O: the defined external symbols of the symbol table,
   private externals left out */
int
binfmt_macho_export(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  while(binfmt_macho_symbol(bf, cursor, s)) {
    macho_symbol_rec rec;

    if(!(s->flags & BINFMT_GLOBAL) || (s->flags & BINFMT_UNDEF))
      continue;

    if(macho_get_symbol(bf->baseaddr, *cursor - 1, &rec) && (rec.type & MACHO_N_PEXT))
      continue;

    return 1;
  }

  return 0;
}
