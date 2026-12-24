#include "../strarray.h"

char*
strarray_at(strarray* stra, size_t n) {
  return n < strarray_size(stra) ? strarray_AT(stra, n) : 0;
}
