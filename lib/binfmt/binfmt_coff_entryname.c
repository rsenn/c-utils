#include "../binfmt_internal.h"
#include "../byte.h"

/* the name of a symbol table entry: eight bytes, or four zero bytes and the
   offset into the string table */
void
binfmt_coff_entryname(const binfmt_coff_symtab* t, const uint8* e, strview* name) {
  if(binfmt_le(e, 4)) {
    name->str = (const char*)e;
    name->len = byte_chr(name->str, 8, '\0');
  } else {
    uint32 off = (uint32)binfmt_le(e + 4, 4);

    name->str = off < t->strsize ? t->strings + off : "";
    name->len = off < t->strsize ? byte_chr(name->str, t->strsize - off, '\0') : 0;
  }
}
