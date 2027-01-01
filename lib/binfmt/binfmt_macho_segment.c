#include "../binfmt_internal.h"
#include "../byte.h"
#include "../macho.h"

/* the image has passed macho_check(), *cursor is the number of the next load
   command */
int
binfmt_macho_segment(const binfmt_file* bf, size_t* cursor, binfmt_segment* s) {
  const macho_load_command* cmd;

  while((cmd = macho_next_command(bf->baseaddr, *cursor))) {
    uint32 prot;

    ++*cursor;

    if(cmd->cmd == MACHO_LC_SEGMENT) {
      const macho_segment_command* g = (const macho_segment_command*)cmd;

      s->name.str = g->segname;
      s->offset = g->fileoff;
      s->filesize = g->filesize;
      s->addr = g->vmaddr;
      s->memsize = g->vmsize;
      prot = g->initprot;
    } else if(cmd->cmd == MACHO_LC_SEGMENT_64) {
      const macho_segment_command_64* g = (const macho_segment_command_64*)cmd;

      s->name.str = g->segname;
      s->offset = g->fileoff;
      s->filesize = g->filesize;
      s->addr = g->vmaddr;
      s->memsize = g->vmsize;
      prot = g->initprot;
    } else
      continue;

    s->name.len = byte_chr(s->name.str, 16, '\0');
    s->paddr = s->addr;

    /* VM_PROT_READ is 1, VM_PROT_WRITE 2 and VM_PROT_EXECUTE 4 */
    s->flags = (prot & 1 ? BINFMT_R : 0) | (prot & 2 ? BINFMT_W : 0) | (prot & 4 ? BINFMT_X : 0);
    return 1;
  }

  return 0;
}
