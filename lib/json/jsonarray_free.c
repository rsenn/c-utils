#include "../json.h"

void
jsonarray_free(jsonarray* ja) {
  stralloc_free(&ja->element);
}
