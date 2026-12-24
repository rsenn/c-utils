#include "../cb_internal.h"

int
cb_insert(critbit_tree* cb, const void* key, size_t keylen) {
  struct critbit_node* node;
  const unsigned char* bytes = key;
  assert(cb);
  assert(key);

  if(!cb->root) {
    cb->root = make_external_node(key, keylen);
    return CB_SUCCESS;
  } else {
    void** iter = &cb->root;
    struct critbit_node* prev = 0;

    for(;;) {
      void* ptr = *iter;

      if(decode_pointer(&ptr) == INTERNAL_NODE) {
        node = (struct critbit_node*)ptr;
        iter = &node->child[cb_direction(node, key, keylen)];
        prev = node;
      } else {
        void* vptr;
        unsigned int mask;
        size_t byte = 0, len;
        struct critbit_node* node;

        from_external_node(ptr, &vptr, &len);

        /* nothing past the end of either one is looked at */
        while(byte < keylen && byte < len && bytes[byte] == ((unsigned char*)vptr)[byte])
          byte++;

        if(byte == keylen && byte == len)
          return CB_EXISTS; /* duplicate entry */

        node = make_internal_node();
        node->byte = byte;
        /* all the bits that differ */
        mask = cb_symbol(key, keylen, byte) ^ cb_symbol(vptr, len, byte);
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        mask |= mask >> 8; /* now, every bit up to the MSB is set to 1 */
        node->mask = (mask & ~(mask >> 1)) ^ 0x1ff;

        /* find the right place to insert, iff prev's crit-bit is later in
         * the string than new crit-bit */

        if(prev && cb_less(node, prev)) {
          for(iter = &cb->root;;) {
            ptr = *iter;

            if(decode_pointer(&ptr) == INTERNAL_NODE) {
              struct critbit_node* next = (struct critbit_node*)ptr;

              if(cb_less(next, node)) {
                iter = &next->child[cb_direction(next, key, keylen)];
              } else {
                break;
              }
            } else {
              assert(!"should never get here");
            }
          }
        }

        {
          int branch = cb_direction(node, key, keylen);

          node->child[branch] = make_external_node(key, keylen);
          node->child[1 - branch] = *iter;
        }

        *iter = (void*)node;

        return CB_SUCCESS;
      }
    }
  }
}
