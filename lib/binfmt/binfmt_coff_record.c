#include "../binfmt_internal.h"
#include "../coff.h"

/* every entry of the symbol table, *cursor is its index, value and section as
   the file holds them */
int
binfmt_coff_record(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  static const char* const types[] = {"null", "void", "char", "short", "int", "long", "float",
                                      "double", "struct", "union", "enum", "moe", "uchar",
                                      "ushort", "uint", "ulong", "longdouble", "slong", "uslong"};
  binfmt_coff_symtab t;
  binfmt_coff_sym sym;
  const uint8* e;
  const char* kind;

  if(!binfmt_coff_table(bf, &t) || *cursor >= t.count)
    return 0;

  e = t.symbols + *cursor * t.entsize;
  binfmt_coff_entry(&t, e, &sym);

  r->number = *cursor;
  r->offset = (uint64)(e - bf->baseaddr);
  r->size = t.entsize;
  r->value = sym.value;
  r->section = t.bigobj ? (unsigned)sym.scnum : (unsigned)(uint16)sym.scnum;
  r->type = sym.sclass;
  r->naux = sym.naux;
  r->bind = "";
  kind = coff_sclass_name((uint8)sym.sclass);

  if(t.microchip) {
    uint32 basic = sym.type & (t.entsize == 20 ? 0x1f : 0x0f);

    if(basic < sizeof(types) / sizeof(*types))
      r->bind = types[basic];

    if(sym.sclass == COFF_C_EOF)
      kind = "EOF";
    else if(sym.sclass == COFF_C_LIST)
      kind = "LIST";
    else if(sym.sclass == COFF_C_SECTION)
      kind = "SECTION";
  }

  r->kind = kind ? kind : "";
  binfmt_coff_entryname(&t, e, &r->name);

  if(r->naux > t.count - *cursor - 1)
    r->naux = t.count - *cursor - 1;

  *cursor += 1 + r->naux;
  return 1;
}
