#include "../coff.h"

static int
within(uint32 off, uint32 n, uint32 elem, size_t size) {
  return off <= size && (!n || n <= (size - off) / elem);
}

/* checks that the headers, the section table, the line numbers, the symbols and
 * the string table of a COFF object of size bytes are inside it, so the
 * functions of this module can walk it. returns NULL if so, otherwise a text
 * that says what is wrong */
const char*
coff_check(void* base, size_t size) {
  coff_file_header* fhdr = coff_header_file(base);
  coff_section_header* sections;
  uint32 nsyms, symoff, elem, end, i;
  uint16 nsections, optsize, n;
  unsigned line;

  if(size < sizeof(*fhdr))
    return "truncated file header";

  optsize = uint16_get(&fhdr->size_of_optional_header);
  sections = coff_header_sections(base, &nsections);

  if(!within(sizeof(*fhdr), optsize, 1, size) ||
     !within(sizeof(*fhdr) + optsize, nsections, sizeof(*sections), size))
    return "the section table is outside the file";

  line = fhdr->machine == COFF_FILE_MACHINE_MICROCHIP_V1 ||
                 fhdr->machine == COFF_FILE_MACHINE_MICROCHIP_V2
             ? COFF_LINE_SIZE_MICROCHIP
             : COFF_LINE_SIZE;

  for(i = 0; i < nsections; i++) {
    n = uint16_get(&sections[i].number_of_linenumbers);

    if(n && !within(uint32_get(&sections[i].pointer_to_linenumbers), n, line, size))
      return "line numbers are outside the file";
  }

  nsyms = uint32_get(&fhdr->number_of_symbols);
  symoff = uint32_get(&fhdr->pointer_to_symbol_table);
  elem = fhdr->machine == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18;

  /* no symbol table at all: neither symbols nor a string table to walk */
  if(!nsyms && !symoff)
    return 0;

  /* without symbols the size of the string table is still read there */
  if(!within(symoff, nsyms, elem, size))
    return "the symbol table is outside the file";

  /* the string table follows, it starts with its size */
  end = symoff + nsyms * elem;

  if(!within(end, 4, 1, size))
    return "no string table";

  {
    uint32 strsize = uint32_get((const char*)base + end);

    if(strsize > size - end)
      return "the string table is outside the file";

    if(strsize > 4 && ((const char*)base)[end + strsize - 1] != '\0')
      return "the string table is not terminated";
  }

  return 0;
}
