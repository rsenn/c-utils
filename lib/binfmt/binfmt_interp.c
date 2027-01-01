#include "../binfmt_internal.h"
#include "../byte.h"
#include "../macho.h"

/* the PT_INTERP segment of ELF, LC_LOAD_DYLINKER of Mach-O */
int
binfmt_interp(const binfmt_file* bf, strview* name) {
  size_t cursor = 0;

  if(bf->type == ELF) {
    binfmt_segment g;

    while(binfmt_next_segment(bf, &cursor, &g) == 1)
      if(g.name.len == 6 && byte_equal(g.name.str, 6, "INTERP")) {
        if(g.offset > bf->filesize || g.filesize > bf->filesize - g.offset)
          return 0;

        name->str = (const char*)bf->baseaddr + g.offset;
        name->len = byte_chr(name->str, (size_t)g.filesize, '\0');
        return name->len > 0;
      }
  } else if(bf->type == MACH_O) {
    const macho_load_command* cmd;

    for(; (cmd = macho_next_command(bf->baseaddr, cursor)); cursor++)
      if(cmd->cmd == MACHO_LC_LOAD_DYLINKER) {
        const macho_dylinker_command* d = (const macho_dylinker_command*)cmd;
        uint32 off = d->name.offset;

        if(off >= cmd->cmdsize)
          return 0;

        name->str = (const char*)cmd + off;
        name->len = byte_chr(name->str, cmd->cmdsize - off, '\0');
        return 1;
      }
  }

  return 0;
}
