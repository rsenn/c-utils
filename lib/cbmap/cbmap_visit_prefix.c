#include "../cbmap_internal.h"
/** mark - Visiting */

int
cbmap_visit_prefix(cbmap_t map, unsigned char* key_prefix, size_t key_prefix_len, cbmap_visitor visitor_fn, void* user_data) {
  unsigned char* p = (unsigned char*)map->root;
  unsigned char* top;
  struct cbmap_data_node* data;
  size_t i;

  if(p == NULL) {
    return 1;
  }
  top = p;

  while(IS_INTERNAL_NODE(p)) {
    struct cbmap_internal_node* q = GET_INTERNAL_NODE(p);
    p = (unsigned char*)q->branch[cbmap_direction(q, key_prefix, key_prefix_len)];

    if(q->byte < key_prefix_len) {
      top = p;
    }
  }
  data = GET_DATA_NODE(p);

  if(data->key_len < key_prefix_len) {
    return 1;
  }

  for(i = 0; i < key_prefix_len; i++) {
    if(data->key[i] != key_prefix[i]) {
      return 1;
    }
  }
  return cbmap_visit(top, visitor_fn, user_data);
}
