#include "../cb_internal.h"

const void*
cb_find(critbit_tree* cb, const void* key, size_t keylen) {
  void *str, *ptr;
  size_t len;
  struct critbit_node* node;

  assert(cb);
  assert(key);

  if(!cb->root)
    return 0;

  for(ptr = cb->root; decode_pointer(&ptr) == INTERNAL_NODE;) {
    node = (struct critbit_node*)ptr;
    ptr = node->child[cb_direction(node, key, keylen)];
  }
  from_external_node(ptr, &str, &len);

  /* an entry which begins with the key counts, see cb_new_kv() */
  if(len >= keylen && byte_diff(key, keylen, str) == 0)
    return str;

  return 0;
}
