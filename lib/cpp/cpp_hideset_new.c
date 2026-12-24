#include "../cpp.h"
#include "../errmsg.h"
#include <stdlib.h>
#include "../cpp_internal.h"
#include "../str.h"

cpp_hideset*
cpp_hideset_new(char* name) {
  cpp_hideset* hs;

  /* the callers chain the result: like cpp_error() this ends the program */
  if(!(hs = alloc_zero(sizeof(cpp_hideset))) || !(hs->name = str_dup(name))) {
    errmsg_warnsys("out of memory", (char*)0);
    exit(1);
  }

  return hs;
}
