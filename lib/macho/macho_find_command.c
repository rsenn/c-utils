#include "../macho.h"

/* the image has passed macho_check(), 0 when there is none of type */
const macho_load_command*
macho_find_command(const void* base, uint32 type) {
  const macho_load_command* cmd;
  size_t i = 0;

  while((cmd = macho_next_command(base, i++)) != NULL)
    if(cmd->cmd == type)
      return cmd;

  return NULL;
}
