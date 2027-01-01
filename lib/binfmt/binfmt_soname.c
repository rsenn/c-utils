#include "../binfmt_internal.h"
#include "../byte.h"
#include "../elf.h"
#include "../macho.h"
#include "../str.h"

/* DT_SONAME of ELF, LC_ID_DYLIB of Mach-O, the export name of a PE */
int
binfmt_soname(const binfmt_file* bf, strview* name) {
  size_t cursor = 0;

  if(bf->type == ELF) {
    binfmt_dynamic d;

    while(binfmt_next_dynamic(bf, &cursor, &d) == 1)
      if(d.tag == ELF_DT_SONAME && d.str.len) {
        *name = d.str;
        return 1;
      }
  } else if(bf->type == MACH_O) {
    const macho_load_command* cmd;

    for(; (cmd = macho_next_command(bf->baseaddr, cursor)); cursor++)
      if(cmd->cmd == MACHO_LC_ID_DYLIB) {
        uint32 off = ((const macho_dylib_command*)cmd)->dylib.name.offset;

        if(off >= cmd->cmdsize)
          return 0;

        name->str = (const char*)cmd + off;
        name->len = byte_chr(name->str, cmd->cmdsize - off, '\0');
        return 1;
      }
  } else if(bf->type == PE) {
    binfmt_field f;

    while(binfmt_next_field(bf, &cursor, &f) == 1)
      if(str_equal(f.group, "export") && str_equal(f.name, "name") && f.str.len) {
        *name = f.str;
        return 1;
      }
  }

  return 0;
}
