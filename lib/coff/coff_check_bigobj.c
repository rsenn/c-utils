#include "../coff.h"
#include "../byte.h"

/* checks that the header, the section table, the line numbers, the symbols and
 * the string table of a bigobj image of size bytes are inside it. returns NULL
 * if so, otherwise a text that says what is wrong */
const char*
coff_check_bigobj(const void* base, size_t size) {
  const coff_bigobj_header* h = base;
  const coff_section_header* s;
  uint32 nsections, nsyms, symoff, strsize, i;
  size_t end;

  if(size < sizeof(*h) || h->sig1 || h->sig2 != 0xffff || h->version < 2 ||
     byte_diff(h->class_id, 16, COFF_BIGOBJ_CLASS_ID))
    return "no bigobj header";

  nsections = uint32_get(&h->number_of_sections);

  if(nsections > (size - sizeof(*h)) / sizeof(*s))
    return "the section table is outside the file";

  s = (const coff_section_header*)(h + 1);

  for(i = 0; i < nsections; i++) {
    uint32 n = uint16_get(&s[i].number_of_linenumbers);
    uint32 off = uint32_get(&s[i].pointer_to_linenumbers);

    if(n && !(off <= size && n <= (size - off) / COFF_LINE_SIZE))
      return "line numbers are outside the file";
  }

  nsyms = uint32_get(&h->number_of_symbols);
  symoff = uint32_get(&h->pointer_to_symbol_table);

  if(!nsyms && !symoff)
    return 0;

  if(!(symoff <= size && nsyms <= (size - symoff) / SYMBOL_SIZE_v2))
    return "the symbol table is outside the file";

  /* the string table follows, it starts with its size */
  end = symoff + (size_t)nsyms * SYMBOL_SIZE_v2;

  if(size - end < 4)
    return "no string table";

  strsize = uint32_get((const char*)base + end);

  if(strsize > size - end)
    return "the string table is outside the file";

  if(strsize > 4 && ((const char*)base)[end + strsize - 1] != '\0')
    return "the string table is not terminated";

  return 0;
}
