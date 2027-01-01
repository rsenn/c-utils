#include "../binfmt.h"

/* the first readable section holding offset, else the headers of a PE */
int
binfmt_offset2addr(const binfmt_file* bf, uint64 offset, uint64* addr) {
  size_t cursor = 0;
  uint64 first = bf->filesize;
  binfmt_section s;

  while(binfmt_next_section(bf, &cursor, &s) == 1) {
    if(!s.filesize)
      continue;

    if((s.flags & BINFMT_R) && offset >= s.offset && offset - s.offset < s.filesize) {
      *addr = s.addr + (offset - s.offset);
      return 1;
    }

    if(s.offset && s.offset < first)
      first = s.offset;
  }

  if(bf->base && offset < first) {
    *addr = bf->base + offset;
    return 1;
  }

  return 0;
}
