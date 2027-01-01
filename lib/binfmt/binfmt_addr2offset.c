#include "../binfmt.h"

/* the first readable section with bytes at addr, 0 when there is none */
int
binfmt_addr2offset(const binfmt_file* bf, uint64 addr, uint64* offset) {
  size_t cursor = 0;
  binfmt_section s;

  while(binfmt_next_section(bf, &cursor, &s) == 1) {
    if((s.flags & BINFMT_R) && addr >= s.addr && addr - s.addr < s.filesize) {
      *offset = s.offset + (addr - s.addr);
      return 1;
    }
  }

  /* the headers of an image are loaded at its base */
  if(bf->base && addr >= bf->base) {
    uint64 off = addr - bf->base, a;

    if(binfmt_offset2addr(bf, off, &a) && a == addr) {
      *offset = off;
      return 1;
    }
  }

  return 0;
}
