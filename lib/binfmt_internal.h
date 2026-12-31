#ifndef BINFMT_INTERNAL_H
#define BINFMT_INTERNAL_H 1

#include "binfmt.h"

/* section readers behind binfmt_next_section() */
int binfmt_elf_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_pe_section(const binfmt_file*, size_t* cursor, binfmt_section*);

#endif
