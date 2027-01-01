#include "../binfmt_internal.h"
#include "../coff.h"

/* every entry of the symbol table, *cursor is its index */
int
binfmt_coff_record(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  static const char* const types[] = {"null", "void", "char", "short", "int", "long", "float", "double",
                                      "struct", "union", "enum", "moe", "uchar", "ushort", "uint", "ulong"};
  binfmt_coff_symtab t;
  const uint8* e;
  const char* kind;

  if(!binfmt_coff_table(bf, &t) || *cursor >= t.count)
    return 0;

  e = t.symbols + *cursor * t.entsize;
  r->number = *cursor;
  r->offset = (uint64)(e - bf->baseaddr);
  r->size = t.entsize;
  r->value = binfmt_le(e + 8, 4);
  r->section = (unsigned)binfmt_le(e + 12, 2);
  r->bind = "";

  /* Microchip has a 32 bit type, then class and number of aux entries */
  if(t.entsize == 20) {
    uint64 type = binfmt_le(e + 14, 4);

    if(type < sizeof(types) / sizeof(*types))
      r->bind = types[type];

    r->type = e[18];
    r->naux = e[19];
  } else {
    r->type = e[16];
    r->naux = e[17];
  }

  kind = coff_sclass_name((uint8)r->type);
  r->kind = kind ? kind : "";
  binfmt_coff_entryname(&t, e, &r->name);

  if(r->naux > t.count - *cursor - 1)
    r->naux = t.count - *cursor - 1;

  *cursor += 1 + r->naux;
  return 1;
}
