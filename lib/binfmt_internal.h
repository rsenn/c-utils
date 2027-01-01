#ifndef BINFMT_INTERNAL_H
#define BINFMT_INTERNAL_H 1

#include "binfmt.h"
#include "uint16.h"
#include "uint32.h"

/* a header member: its name, place and length in bytes */
typedef struct {
  const char* name;
  uint16 offset, size;
} binfmt_member;

#define BINFMT_MEMBER(type, member) \
  { #member, (uint16)(size_t) & ((type*)0)->member, sizeof(((type*)0)->member) }

/* member *index of the struct at p, 1 when there is one, else subtracts n
   from *index and returns 0 */
int binfmt_field_read(const uint8* p, const binfmt_member*, size_t n,
                      const char* group, size_t* index, binfmt_field*);

/* header readers behind binfmt_next_field() */
int binfmt_elf_field(const binfmt_file*, size_t* cursor, binfmt_field*);
int binfmt_coff_field(const binfmt_file*, size_t* cursor, binfmt_field*);
int binfmt_pe_field(const binfmt_file*, size_t* cursor, binfmt_field*);
int binfmt_macho_field(const binfmt_file*, size_t* cursor, binfmt_field*);
int binfmt_pe_directory(const binfmt_file*, size_t* cursor, binfmt_section*);

int binfmt_elf_segment(const binfmt_file*, size_t* cursor, binfmt_segment*);
int binfmt_macho_segment(const binfmt_file*, size_t* cursor, binfmt_segment*);
int binfmt_elf_dynamic(const binfmt_file*, size_t* cursor, binfmt_dynamic*);

/* the symbol table of a COFF or PE image */
typedef struct {
  const uint8* fhdr; /* the COFF file header */
  const uint8* symbols;
  uint32 count;
  unsigned entsize;  /* 18, Microchip 20 */
  const char* strings;
  uint32 strsize;
} binfmt_coff_symtab;

/* little endian value of n bytes */
uint64 binfmt_le(const uint8* p, unsigned n);

int binfmt_coff_table(const binfmt_file*, binfmt_coff_symtab*);
void binfmt_coff_entryname(const binfmt_coff_symtab*, const uint8* entry, strview*);

int binfmt_elf_record(const binfmt_file*, size_t* cursor, binfmt_record*);
int binfmt_macho_record(const binfmt_file*, size_t* cursor, binfmt_record*);
int binfmt_omf_records(const binfmt_file*, size_t* cursor, binfmt_record*);
int binfmt_omf_aux(const binfmt_file*, const binfmt_record*, size_t* cursor, binfmt_field*);
int binfmt_coff_record(const binfmt_file*, size_t* cursor, binfmt_record*);
int binfmt_coff_aux(const binfmt_file*, const binfmt_record*, size_t* cursor, binfmt_field*);
int binfmt_coff_line(const binfmt_file*, size_t* cursor, binfmt_line*);

/* section readers behind binfmt_next_section() */
int binfmt_elf_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_coff_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_pe_section(const binfmt_file*, size_t* cursor, binfmt_section*);

/* OMF: record walk, index field, LNAMES entry and SEGDEF entry */
int binfmt_omf_record(const binfmt_file*, size_t* pos, uint8* type, const uint8** body, size_t* len);
int binfmt_omf_index(const uint8** p, const uint8* end, unsigned* index);
void binfmt_omf_name(const binfmt_file*, unsigned index, strview* name);
int binfmt_omf_segment(const binfmt_file*, size_t index, binfmt_section*);
int binfmt_omf_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_omf_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

int binfmt_macho_section(const binfmt_file*, size_t* cursor, binfmt_section*);
int binfmt_macho_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);
int binfmt_macho_import(const binfmt_file*, size_t* cursor, binfmt_import*);
int binfmt_macho_export(const binfmt_file*, size_t* cursor, binfmt_symbol*);
int binfmt_macho_needed(const binfmt_file*, size_t* cursor, const char** lib, size_t* len);

/* rewrite a "/123" section name into the image's COFF string table */
void binfmt_coff_name(const binfmt_file*, const uint8*, binfmt_section*);

/* symbol readers behind binfmt_next_symbol() */
int binfmt_elf_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);
int binfmt_coff_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

/* .dynsym and its string table */
typedef struct {
  const uint8* sym;
  size_t count, entsize;
  const char* str;
  size_t strsize;
} binfmt_elf_table;

/* 1 when the image has a .dynsym that lies inside the file, else 0 */
int binfmt_elf_dynsym(const binfmt_file*, binfmt_elf_table*);

/* binfmt_flags of the ELF section with index shndx */
unsigned binfmt_elf_secflags(const binfmt_file*, unsigned shndx);

/* export readers behind binfmt_next_export() */
int binfmt_elf_export(const binfmt_file*, size_t* cursor, binfmt_symbol*);
int binfmt_pe_export(const binfmt_file*, size_t* cursor, binfmt_symbol*);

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
