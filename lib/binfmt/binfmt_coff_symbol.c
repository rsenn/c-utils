#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include "../str.h"
#include "../uint32.h"

/* the image has passed binfmt_init_coff() */
int
binfmt_coff_symbol(const binfmt_file* bf, size_t* cursor, binfmt_symbol* s) {
  const uint8* x = bf->baseaddr;
  const coff_file_header* fhdr = (const coff_file_header*)x;
  const coff_section_header* sections;
  const coff_symtab_entry* e;
  uint32 nsyms, strsize, secchars;
  uint16 nsections;

  nsyms = uint32_get(&fhdr->number_of_symbols);

  while(*cursor < nsyms) {
    e = coff_index_symtab((void*)x, *cursor);
    if(!e)
      return 0;
    uint8 numaux = e->e.numaux;
    size_t this_cursor = *cursor;
    (*cursor)++;

    /* skip auxiliary entries */
    while(*cursor < nsyms && numaux > 0) {
      (*cursor)++;
      numaux--;
    }

    /* skip file symbols and section symbols */
    if(e->e.sclass == COFF_C_FILE || (e->e.sclass >= 100 && e->e.sclass < 105))
      continue;

    /* skip section symbols (sclass 3 with name starting with '.') */
    if(e->e.sclass == COFF_C_STATIC) {
      int is_section = 0;
      if(e->e.zeroes != 0) {
        size_t i;
        for(i = 0; i < COFF_E_SYMNMLEN; i++) {
          if(e->e.name[i] == '.') {
            is_section = 1;
            break;
          }
          if(e->e.name[i] == '\0')
            break;
        }
      } else {
        /* name is in string table */
        const char* strtab = coff_get_strtab((void*)x, &strsize);
        if(e->e.offset < strsize) {
          const char* name = strtab + e->e.offset;
          if(name[0] == '.')
            is_section = 1;
        }
      }
      if(is_section)
        continue;
    }

    /* process this symbol */
    switch(e->e.sclass) {
      case COFF_C_EXT:
        s->flags = BINFMT_GLOBAL;
        break;

      case COFF_C_ALIAS:
        s->flags = BINFMT_WEAK;
        break;

      case COFF_C_STATIC:
        s->flags = 0;
        break;

      default:
        s->flags = 0;
        break;
    }

    if(e->e.scnum == COFF_SECTION_UNDEF)
      s->flags |= BINFMT_UNDEF;
    else if(e->e.type & 0x20)
      s->flags |= BINFMT_FUNC;
    else
      s->flags |= BINFMT_OBJECT;

    s->secflags = 0;
    if(e->e.scnum != 0 && e->e.scnum != COFF_SECTION_ABSOLUTE && e->e.scnum != COFF_SECTION_DEBUG) {
      nsections = uint16_get(&fhdr->number_of_sections);
      sections = coff_header_sections((void*)x, NULL);

      if((size_t)e->e.scnum <= nsections) {
        secchars = uint32_get(&sections[e->e.scnum - 1].characteristics);

        if(secchars & 0x40000000)
          s->secflags |= BINFMT_R;
        if(secchars & 0x80000000)
          s->secflags |= BINFMT_W;
        if(secchars & 0x20000000)
          s->secflags |= BINFMT_X;
        if(secchars & 0x00000080)
          s->secflags |= BINFMT_BSS;
      }
    }

    s->value = uint32_get(&e->e.value);
    s->size = 0;

    if(e->e.zeroes == 0) {
      const char* strtab = coff_get_strtab((void*)x, &strsize);

      /* the offset comes from the file: a bad one skips the symbol */
      if(e->e.offset < strsize) {
        s->name.str = strtab + e->e.offset;
        s->name.len = str_len(s->name.str);
      } else {
        s->name.str = "";
        s->name.len = 0;
      }
    } else {
      s->name.str = (const char*)e->e.name;
      s->name.len = byte_chr((const char*)e->e.name, COFF_E_SYMNMLEN, '\0');
    }

    return 1;
  }

  return 0;
}