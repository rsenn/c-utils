#include "../binfmt_internal.h"
#include "../coff.h"

/* binfmt_flags from the IMAGE_SCN_* bits or from the Microchip STYP_* ones */
unsigned
binfmt_coff_scnflags(const binfmt_coff_symtab* t, uint32 chars) {
  unsigned flags = 0;

  if(t->microchip) {
    if(chars & COFF_STYP_TEXT)
      flags |= BINFMT_R | BINFMT_X;

    if(chars & (COFF_STYP_DATA | COFF_STYP_BSS))
      flags |= BINFMT_R | BINFMT_W;

    if(chars & COFF_STYP_DATA_ROM)
      flags |= BINFMT_R;
  } else {
    if(chars & 0x40000000)
      flags |= BINFMT_R;

    if(chars & 0x80000000)
      flags |= BINFMT_W;

    if(chars & 0x20000000)
      flags |= BINFMT_X;
  }

  if(chars & 0x00000080)
    flags |= BINFMT_BSS;

  return flags;
}
