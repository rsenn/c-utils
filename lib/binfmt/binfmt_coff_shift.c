#include "../binfmt_internal.h"
#include "../coff.h"

/* 1 for the program memory sections of a Microchip PIC with word addresses */
unsigned
binfmt_coff_shift(const binfmt_coff_symtab* t, uint32 chars) {
  return t->shift && (chars & (COFF_STYP_TEXT | COFF_STYP_DATA_ROM));
}
