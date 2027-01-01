#ifndef BINFMT_INTERNAL_H
#define BINFMT_INTERNAL_H 1

#include "binfmt.h"
#include "uint32.h"

/* section readers behind binfmt_next_section() */
int binfmt_elf_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_coff_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_pe_section(const binfmt_file*, size_t* cursor, binfmt_section*);

/* rewrite a "/123" section name into the image's COFF string table */
void binfmt_coff_name(const binfmt_file*, const uint8*, binfmt_section*);

/* symbol readers behind binfmt_next_symbol() */
int binfmt_elf_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);
int binfmt_coff_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

/* needed library readers behind binfmt_next_needed() */
int binfmt_elf_needed(const binfmt_file*, size_t* cursor, const char**, size_t*);
int binfmt_pe_needed(const binfmt_file*, size_t* cursor, const char**, size_t*);

/* import readers behind binfmt_next_import() */
int binfmt_elf_import(const binfmt_file*, size_t* cursor, binfmt_import*);
int binfmt_pe_import(const binfmt_file*, size_t* cursor, binfmt_import*);

/* COFF symbol table walk shared by COFF and PE */
int binfmt_coff_walk(const binfmt_file*, const void* fhdr,
                     const void* sections, uint32 nsections,
                     size_t* cursor, binfmt_symbol*, uint32* scnum);

#endif
