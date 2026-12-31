#include "../macho.h"

/* the image has passed macho_check(), the name of the dylib referenced by
   ordinal (1 first), 0 when there is none */
const char*
macho_dylib_name(const void* base, uint32 ordinal) {
  const macho_load_command* cmd;
  size_t i = 0;
  uint32 number = 0;

  while((cmd = macho_next_command(base, i++)) != NULL) {
    if(cmd->cmd != MACHO_LC_LOAD_DYLIB && cmd->cmd != MACHO_LC_LOAD_WEAK_DYLIB &&
       cmd->cmd != MACHO_LC_REEXPORT_DYLIB && cmd->cmd != MACHO_LC_LAZY_LOAD_WEAK_DYLIB &&
       cmd->cmd != MACHO_LC_UPWARD_DYLIB)
      continue;

    if(++number == ordinal)
      return (const char*)cmd + ((const macho_dylib_command*)cmd)->dylib.name.offset;
  }

  return 0;
}
