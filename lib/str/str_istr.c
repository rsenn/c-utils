#include "../str.h"

/* first occurrence of find in s, ignoring the case of ASCII letters,
   or 0 if there is none. an empty find matches at s */
char*
str_istr(char* s, char* find) {
  size_t len = str_len(find);

  if(!len)
    return s;

  for(; *s; s++)
    if(!str_case_diffn(s, find, len))
      return s;

  return 0;
}
