#include "../binfmt_internal.h"
#include "../macho.h"

/* the load commands */
int
binfmt_macho_record(const binfmt_file* bf, size_t* cursor, binfmt_record* r) {
  static const char* const kinds[] = {"", "SEGMENT", "SYMTAB", "SYMSEG", "THREAD", "UNIXTHREAD", "LOADFVMLIB",
                                      "IDFVMLIB", "IDENT", "FVMFILE", "PREPAGE", "DYSYMTAB", "LOAD_DYLIB",
                                      "ID_DYLIB", "LOAD_DYLINKER", "ID_DYLINKER", "PREBOUND_DYLIB", "ROUTINES",
                                      "SUB_FRAMEWORK", "SUB_UMBRELLA", "SUB_CLIENT", "SUB_LIBRARY",
                                      "TWOLEVEL_HINTS", "PREBIND_CKSUM", "LOAD_WEAK_DYLIB", "SEGMENT_64",
                                      "ROUTINES_64", "UUID"};
  const macho_load_command* cmd;
  uint32 type;

  if(!(cmd = macho_next_command(bf->baseaddr, *cursor)))
    return 0;

  type = cmd->cmd & ~MACHO_LC_REQ_DYLD;
  r->number = *cursor;
  r->offset = (uint64)((const uint8*)cmd - bf->baseaddr);
  r->size = cmd->cmdsize;
  r->type = cmd->cmd;
  r->kind = type < sizeof(kinds) / sizeof(*kinds) ? kinds[type] : "";
  r->bind = "";
  r->name.str = "";
  ++*cursor;
  return 1;
}
