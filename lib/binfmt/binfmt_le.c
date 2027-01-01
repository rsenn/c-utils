#include "../binfmt_internal.h"

uint64
binfmt_le(const uint8* p, unsigned n) {
  uint64 v = 0;

  while(n--)
    v = v << 8 | p[n];

  return v;
}
