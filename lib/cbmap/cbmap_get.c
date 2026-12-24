#include "../byte.h"
#include "../cbmap_internal.h"

/** mark - cbmap_get */

int
cbmap_get(cbmap_t map, void* key, size_t key_len, void** value, size_t* value_len) {
  unsigned char* p = (unsigned char*)map->root;
  struct cbmap_data_node* data;

  if(p == NULL || key == NULL) {
    return 0;
  }

  while(IS_INTERNAL_NODE(p)) {
    struct cbmap_internal_node* q = GET_INTERNAL_NODE(p);
    p = (unsigned char*)q->branch[cbmap_direction(q, key, key_len)];
  }

  data = (struct cbmap_data_node*)p;

  if(data->key_len == key_len) {
    if(KEY_COMPARE(data->key, key, key_len) == 0) {
      if(value)
        *value = (void*)data->value;
      if(value_len)
        *value_len = data->value_len;
      return FOUND;
    }
  }

  return NOT_FOUND;
}
