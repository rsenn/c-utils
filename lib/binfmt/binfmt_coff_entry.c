#include "../binfmt_internal.h"

/* a symbol table entry in one of three layouts, by entry size and header:
   classic (18), Microchip v2 (32 bit type) and bigobj (32 bit section) */
void
binfmt_coff_entry(const binfmt_coff_symtab* t, const uint8* e, binfmt_coff_sym* s) {
  s->value = (uint32)binfmt_le(e + 8, 4);

  if(t->bigobj) {
    s->scnum = (int32)binfmt_le(e + 12, 4);
    s->type = (uint32)binfmt_le(e + 16, 2);
  } else {
    uint32 scnum = (uint32)binfmt_le(e + 12, 2);

    /* MS counts sections up to 0xfeff, the top values are the special ones */
    s->scnum = scnum >= 0xff00 ? (int32)scnum - 0x10000 : (int32)scnum;
    s->type = (uint32)binfmt_le(e + 14, t->entsize == 20 ? 4 : 2);
  }

  s->sclass = e[t->entsize - 2];
  s->naux = e[t->entsize - 1];
}
