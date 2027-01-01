#include "../binfmt_internal.h"
#include "../coff.h"

/* next symbol of a COFF or PE image: file, block, section and listing entries
 * are skipped. *scnum receives its section number. Returns 1, 0 at the end,
 * -1 when the symbol table or the string table size is outside the file */
int
binfmt_coff_walk(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s, uint32* scnum) {
  binfmt_coff_symtab t;
  binfmt_coff_sym sym;
  const uint8* e;

  if(!binfmt_coff_table(bf, &t))
    return binfmt_le(t.fhdr + (t.bigobj ? 52 : 12), 4) ? -1 : 0;

  if(bf->filesize - (size_t)((const uint8*)t.strings - bf->baseaddr) < 4)
    return -1;

  while(*cursor < t.count) {
    uint32 chars = 0;
    int func;

    e = t.symbols + *cursor * t.entsize;
    binfmt_coff_entry(&t, e, &sym);
    *cursor += 1 + sym.naux;

    if(sym.sclass == COFF_C_FILE || (sym.sclass >= COFF_C_BLOCK && sym.sclass <= COFF_C_LINE))
      continue;

    if(t.microchip && sym.sclass >= COFF_C_EOF && sym.sclass <= COFF_C_SECTION)
      continue;

    binfmt_coff_entryname(&t, e, &s->name);

    /* section symbols */
    if(sym.sclass == COFF_C_STATIC && s->name.len && s->name.str[0] == '.')
      continue;

    s->flags = sym.sclass == COFF_C_EXT ? BINFMT_GLOBAL : sym.sclass == COFF_C_ALIAS ? BINFMT_WEAK : 0;
    s->secflags = 0;
    s->section = 0;
    s->size = 0;

    if(sym.scnum > 0 && (uint32)sym.scnum <= t.nsections) {
      chars = (uint32)binfmt_le(t.sections + (size_t)(sym.scnum - 1) * 40 + 36, 4);
      s->section = (unsigned)sym.scnum;
      s->secflags = binfmt_coff_scnflags(&t, chars);
    }

    /* the derived type says function, 2 behind the basic type of 4 or 5 bits.
       PIC assemblers give none, there a global label in code is a function */
    if(t.microchip)
      func = sym.type >> (t.entsize == 20 ? 5 : 4) == 2 ||
             (sym.sclass == COFF_C_EXT && (chars & COFF_STYP_TEXT));
    else
      func = sym.type & 0x20;

    s->flags |= sym.scnum == 0 ? BINFMT_UNDEF : func ? BINFMT_FUNC : BINFMT_OBJECT;
    s->value = (uint64)sym.value << binfmt_coff_shift(&t, chars);

    *scnum = (uint32)sym.scnum;
    return 1;
  }

  return 0;
}
