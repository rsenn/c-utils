#include "../binfmt_internal.h"
#include "../macho.h"

/* section reader of Mach-O. The name is the section name without its segment.
   An object file has one unnamed segment with all permissions, so a section
   without instructions reads as writable there */
int
binfmt_macho_section(const binfmt_file* bf, size_t* cursor, binfmt_section* s) {
  macho_section_rec rec;
  uint32 type;

  if(!macho_get_section(bf->baseaddr, *cursor, &rec))
    return 0;

  ++*cursor;
  type = rec.flags & MACHO_SECTION_TYPE;

  s->name = rec.sectname;
  s->index = *cursor;
  s->addr = rec.addr;
  s->size = rec.size;
  s->offset = rec.offset;
  s->filesize = rec.size;
  s->flags = BINFMT_R;
  s->type = type;
  s->rawflags = rec.flags;
  s->align = rec.align < 64 ? (uint64)1 << rec.align : 0;

  if(rec.flags & (MACHO_S_ATTR_PURE_INSTRUCTIONS | MACHO_S_ATTR_SOME_INSTRUCTIONS))
    s->flags |= BINFMT_X;
  else if(rec.initprot & 2) /* VM_PROT_WRITE */
    s->flags |= BINFMT_W;

  if(type == MACHO_S_ZEROFILL || type == MACHO_S_GB_ZEROFILL || type == MACHO_S_THREAD_LOCAL_ZEROFILL) {
    s->flags |= BINFMT_BSS;
    s->filesize = 0;
  }

  return 1;
}
