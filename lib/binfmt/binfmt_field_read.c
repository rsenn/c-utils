#include "../binfmt_internal.h"

/* the members are little endian integers of at most 8 bytes */
int
binfmt_field_read(const uint8* p, const binfmt_member* m, size_t n,
                  const char* group, size_t* index, binfmt_field* f) {
  unsigned i;

  if(*index >= n) {
    *index -= n;
    return 0;
  }

  m += *index;
  f->group = group;
  f->name = m->name;
  f->size = m->size;
  f->str.str = "";
  f->str.len = 0;
  f->value = 0;

  for(i = m->size; i--;)
    f->value = f->value << 8 | p[m->offset + i];

  return 1;
}
