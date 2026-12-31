/* lists the external symbols of the __text section of a 32 bit Mach-O file */

#include "../../lib/buffer.h"
#include "../../lib/errmsg.h"
#include "../../lib/macho.h"
#include "../../lib/mmap.h"
#include "../../lib/str.h"

static const char* filename;

static int
bad(const char* why) {
  errmsg_warn(filename, ": ", why, 0);
  return 1;
}

int
main(int argc, char** argv) {
  char* content;
  size_t length, offset, j;
  macho_mach_header* header;
  uint32 i, section_index = 0, text_section_index = 0;

  errmsg_iam(argv[0]);

  if(argc < 2) {
    buffer_putm_internal(buffer_2, "usage: ", argv[0], " <file.dylib>\n", NULL);
    buffer_flush(buffer_2);
    return 1;
  }

  filename = argv[1];

  if(!(content = mmap_private(filename, &length)))
    return bad("cannot read the file");

  header = (macho_mach_header*)content;

  if(length < sizeof(*header) || header->magic != MACHO_MH_MAGIC)
    return bad("not Mach-O 32");

  offset = sizeof(*header);

  /* every offset and count below comes from the file */
  for(i = 0; i < header->ncmds; i++) {
    macho_load_command* load = (macho_load_command*)(content + offset);

    if(length - offset < sizeof(*load) || load->cmdsize < sizeof(*load) || load->cmdsize > length - offset)
      return bad("truncated load command");

    if(load->cmd == MACHO_LC_SEGMENT) {
      macho_segment_command* segment = (macho_segment_command*)load;
      macho_section* section = (macho_section*)(segment + 1);

      if(load->cmdsize < sizeof(*segment) ||
         segment->nsects > (load->cmdsize - sizeof(*segment)) / sizeof(*section))
        return bad("the sections do not fit in their segment");

      for(j = 0; j < segment->nsects; j++) {
        section_index++;

        if(!str_diffn(section[j].segname, "__TEXT", sizeof(section[j].segname)) &&
           !str_diffn(section[j].sectname, "__text", sizeof(section[j].sectname)))
          text_section_index = section_index;
      }

    } else if(load->cmd == MACHO_LC_SYMTAB) {
      macho_symtab_command* table = (macho_symtab_command*)load;
      macho_nlist* symbol;
      const char* strings;

      if(load->cmdsize < sizeof(*table) || table->symoff > length ||
         table->nsyms > (length - table->symoff) / sizeof(*symbol) || table->stroff > length ||
         table->strsize > length - table->stroff)
        return bad("the symbol table is outside the file");

      symbol = (macho_nlist*)(content + table->symoff);
      strings = content + table->stroff;

      if(table->strsize && strings[table->strsize - 1])
        return bad("the string table is not terminated");

      for(j = 0; j < table->nsyms; j++, symbol++) {
        uint32 n = symbol->n_strx;

        if((symbol->n_type & MACHO_N_TYPE) != MACHO_N_SECT || symbol->n_sect != text_section_index ||
           !(symbol->n_type & MACHO_N_EXT))
          continue;

        if(n >= table->strsize)
          return bad("a symbol name is outside the string table");

        /* without the leading underscore */
        buffer_puts(buffer_1, "found: ");
        buffer_puts(buffer_1, strings + n + (strings[n] == '_'));
        buffer_putnlflush(buffer_1);
      }
    }

    offset += load->cmdsize;
  }

  mmap_unmap(content, length);
  return 0;
}
