#include "../str.h"
#include "../byte.h"

/* pointer past the leading bytes of s which are in charset */
char*
str_triml(char* s, const char* charset, unsigned int charsetlen) {
  while(*s && byte_chr(charset, charsetlen, *s) != charsetlen)
    ++s;

  return s;
}
