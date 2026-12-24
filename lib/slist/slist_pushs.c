#include "../slist.h"
#include "../str.h"
#include "../alloc.h"

#include <stdlib.h>

int
slist_pushs(slink** list, const char* s) {
  slink** ptr = list;
  slink* n;

  if((n = (slink*)alloc(sizeof(slink*) + sizeof(char*))) == NULL)
    return 0;

  if(!(*((const char**)&n[1]) = str_dup(s))) {
    alloc_free(n);
    return 0;
  }

  while(*ptr)
    ptr = &(*ptr)->next;

  n[0].next = NULL;
  *ptr = n;
  return 1;
}
