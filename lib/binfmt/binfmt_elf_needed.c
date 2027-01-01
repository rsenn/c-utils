#include "../binfmt_internal.h"
#include "../elf.h"

/* the DT_NEEDED entries of the dynamic segment */
int
binfmt_elf_needed(const binfmt_file* bf, size_t* cursor, const char** lib, size_t* len) {
  binfmt_dynamic d;

  while(binfmt_elf_dynamic(bf, cursor, &d) == 1)
    if(d.tag == ELF_DT_NEEDED && d.str.len) {
      *lib = d.str.str;
      *len = d.str.len;
      return 1;
    }

  return 0;
}
