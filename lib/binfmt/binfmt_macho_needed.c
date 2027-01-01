#include "../binfmt_internal.h"
#include "../macho.h"
#include "../str.h"

/* needed library reader of Mach-O: the load commands that name a dylib,
   *cursor is the number of the next load command */
int
binfmt_macho_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  const macho_load_command* cmd;

  while((cmd = macho_next_command(bf->baseaddr, *cursor))) {
    ++*cursor;

    if(cmd->cmd != MACHO_LC_LOAD_DYLIB && cmd->cmd != MACHO_LC_LOAD_WEAK_DYLIB &&
       cmd->cmd != MACHO_LC_REEXPORT_DYLIB && cmd->cmd != MACHO_LC_LAZY_LOAD_WEAK_DYLIB &&
       cmd->cmd != MACHO_LC_UPWARD_DYLIB)
      continue;

    *lib = (const char*)cmd + ((const macho_dylib_command*)cmd)->dylib.name.offset;
    *len = str_len(*lib);
    return 1;
  }

  return 0;
}
