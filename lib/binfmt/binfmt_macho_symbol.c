#include "../binfmt_internal.h"
#include "../macho.h"

/* symbol reader of Mach-O: the symbol table without the debugger entries.
   Names keep their leading underscore. A common symbol has its size */
int
binfmt_macho_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  macho_symbol_rec rec;

  while(macho_get_symbol(bf->baseaddr, *cursor, &rec)) {
    binfmt_section sec;
    size_t index;
    unsigned type;

    ++*cursor;

    if(rec.type & MACHO_N_STAB)
      continue;

    type = rec.type & MACHO_N_TYPE;
    index = (size_t)rec.sect - 1;

    s->name = rec.name;
    s->value = rec.value;
    s->size = 0;
    s->flags = rec.type & MACHO_N_EXT ? BINFMT_GLOBAL : 0;
    s->secflags = 0;
    s->section = 0;

    if(type == MACHO_N_UNDF && rec.value && (rec.type & MACHO_N_EXT)) {
      /* common: no section yet, the value is the size */
      s->size = rec.value;
      s->value = 0;
      s->flags |= BINFMT_OBJECT;
      s->secflags = BINFMT_R | BINFMT_W | BINFMT_BSS;
    } else if(type == MACHO_N_UNDF || type == MACHO_N_PBUD) {
      s->flags |= BINFMT_UNDEF;

      if(rec.desc & 0x40) /* N_WEAK_REF */
        s->flags |= BINFMT_WEAK;
    } else {
      if(rec.desc & 0x80) /* N_WEAK_DEF */
        s->flags |= BINFMT_WEAK;

      if(type == MACHO_N_SECT && rec.sect && binfmt_macho_section(bf, &index, &sec)) {
        s->section = rec.sect;
        s->secflags = sec.flags;
        s->flags |= sec.flags & BINFMT_X ? BINFMT_FUNC : BINFMT_OBJECT;
      }
    }

    return 1;
  }

  return 0;
}
