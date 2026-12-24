#include "../alloc.h"
#include "../strarray.h"
#include <stdlib.h>

void
strarray_free(strarray* arr) {
  size_t i, n = strarray_size(arr);

  /* strarray_set() may have left gaps, so every place is looked at */
  for(i = 0; i < n; ++i)
    alloc_free(strarray_AT(arr, i));

  array_reset(&arr->a);
}
