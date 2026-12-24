#include "../json.h"
#include "../byte.h"

void
jsonarray_init(jsonarray* ja) {
  byte_zero(ja, sizeof(jsonarray));
}
