#include "../binfmt_internal.h"
#include "../coff.h"
#include "../byte.h"
#include "../uint32.h"

/* Walk COFF symbol table. fhdr is the COFF file header inside the image,
 * sections its section headers. *scnum receives the section number of the
 * symbol returned. Returns 1 on symbol found, 0 at end, -1 on error. */
int
binfmt_coff_walk(const binfmt_file* bf, const void* fhdr,
                 const void* sections, uint32 nsections,
                 size_t* cursor, binfmt_symbol* s, uint32* scnum) {
  const uint8* x = bf->baseaddr;
  const coff_file_header* fh = (const coff_file_header*)fhdr;
  const coff_section_header* secs = (const coff_section_header*)sections;
  const coff_symtab_entry* e;
  uint32 nsyms, strsize;
  uint32 symtab_off;
  size_t symtab_size, symsize;
  const char* strtab;
  uint8 numaux;
  size_t this_cursor;

  nsyms = uint32_get(&fh->number_of_symbols);
  symtab_off = uint32_get(&fh->pointer_to_symbol_table);

  /* Missing symbol table */
  if(nsyms == 0)
    return 0;

  /* Check symbol table against file size */
  symsize = fh->machine == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18;

  /* divide, the product can wrap around */
  if(!(symtab_off <= bf->filesize && nsyms <= (bf->filesize - symtab_off) / symsize))
    return -1;

  symtab_size = (size_t)nsyms * symsize;

  strtab = (const char*)(x + symtab_off + symtab_size);

  /* Check string table: need 4 bytes for strsize field */
  if(!( (uint8*)strtab + sizeof(uint32) <= x + bf->filesize ))
    return -1;

  strsize = uint32_get(strtab);

  /* strsize includes the 4-byte size field, so check strsize <= file_end - strtab */
  if(!( strsize <= (uint32)(x + bf->filesize - (uint8*)strtab) ))
    return -1;

  while(*cursor < nsyms) {
    e = (const coff_symtab_entry*)(x + symtab_off + *cursor * (fh->machine == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18));
    if((const uint8*)e + (fh->machine == COFF_FILE_MACHINE_MICROCHIP_V2 ? 20 : 18) > x + bf->filesize)
      return -1;

    numaux = e->e.numaux;
    this_cursor = *cursor;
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
    s->section = 0;
    if(e->e.scnum != 0 && e->e.scnum != COFF_SECTION_ABSOLUTE && e->e.scnum != COFF_SECTION_DEBUG) {
      if((size_t)e->e.scnum <= nsections) {
        s->section = e->e.scnum;

        uint32 secchars = uint32_get(&secs[e->e.scnum - 1].characteristics);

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
      /* the offset comes from the file: a bad one skips the symbol */
      if(e->e.offset < strsize) {
        s->name.str = strtab + e->e.offset;
        s->name.len = byte_chr(s->name.str, strsize - e->e.offset, '\0');
      } else {
        s->name.str = "";
        s->name.len = 0;
      }
    } else {
      s->name.str = (const char*)e->e.name;
      s->name.len = byte_chr((const char*)e->e.name, COFF_E_SYMNMLEN, '\0');
    }

    *scnum = (uint32)e->e.scnum;
    return 1;
  }

  return 0;
}