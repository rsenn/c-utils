/**
 * @defgroup   binfmt
 * @brief      BINFMT module.
 * @{
 */
#ifndef BINFMT_H
#define BINFMT_H 1

#include "typedefs.h"
#include "uint8.h"
#include "uint32.h"
#include "uint64.h"
#include "strview.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PE, ELF, MACH_O, COFF, OMF } binfmt_type;

typedef enum { B32, B64 } binfmt_bits;

typedef enum { BINFMT_X = 1, BINFMT_W = 2, BINFMT_R = 4, BINFMT_BSS = 8 } binfmt_flags;

typedef struct {
  strview name;     /* points into the image, not NUL terminated */
  uint64 addr;      /* virtual address when loaded */
  uint64 size;      /* bytes in memory */
  uint64 offset;    /* position in the file */
  uint64 filesize;  /* bytes in the file, 0 for BSS */
  unsigned flags;   /* binfmt_flags */
  unsigned index;   /* the number the format gives the section, never 0 */
  uint32 type;      /* as the format calls it, 0 if it has none */
  uint64 rawflags;  /* the flags word of the format */
  uint64 align;     /* in bytes, 0 if unknown */
} binfmt_section;

typedef struct {
  strview name;     /* ELF: the type of the header, Mach-O: segment name */
  uint64 offset, filesize;
  uint64 addr, memsize;
  uint64 paddr;
  unsigned flags;   /* BINFMT_R, BINFMT_W, BINFMT_X */
} binfmt_segment;

typedef struct {
  uint64 tag, value;
  const char* name; /* of the tag, "" if unknown */
  strview str;      /* for the tags that name a string */
} binfmt_dynamic;

typedef enum { BINFMT_GLOBAL = 1, BINFMT_WEAK = 2, BINFMT_UNDEF = 4,
               BINFMT_FUNC = 8, BINFMT_OBJECT = 16 } binfmt_symflags;

typedef struct {
  strview name;
  uint64 value, size;
  unsigned flags;     /* binfmt_symflags */
  unsigned secflags;  /* binfmt_flags of its section, 0 if none */
  unsigned section;   /* index of its section, 0 when the reader knows none */
  unsigned ordinal;   /* export number of a PE, else 0 */
} binfmt_symbol;

typedef struct {
  strview lib;     /* the library the symbol comes from, empty if unknown */
  strview name;    /* the imported symbol, empty for ordinal imports */
  unsigned ordinal; /* for ordinal imports, 0 for name imports */
  unsigned hint;    /* PE name imports: guess of the export number, else 0 */
} binfmt_import;

typedef struct {
  const char* group; /* "file", "optional" or "export" */
  const char* name;  /* the member, as the format calls it */
  uint64 value;
  unsigned size;     /* bytes of the member */
  strview str;       /* the text the value points to, mostly empty */
} binfmt_field;

typedef struct {
  uint64 number;    /* of the entry in its table */
  uint64 offset;    /* position of the entry in the file */
  uint64 size;      /* of the symbol, or bytes of the record or command */
  uint64 value;
  unsigned type;    /* the type or storage class number */
  unsigned section; /* section number of a symbol, else 0 */
  unsigned naux;    /* COFF: auxiliary entries that follow */
  const char* kind; /* name of the type, "" if unknown */
  const char* bind; /* ELF binding, Microchip data type, else "" */
  strview name;
} binfmt_record;

typedef struct {
  unsigned section; /* number of the section the entry belongs to */
  unsigned line;    /* 0 for the entry that starts a function */
  uint64 addr;      /* of the code, 0 when line is 0 */
  uint64 offset;    /* of the code in the file, 0 when line is 0 */
  strview name;     /* the function, when line is 0, Microchip: the file */
} binfmt_line;

typedef struct binfmt_file {
  uint8* baseaddr;
  size_t filesize;
  binfmt_type type;
  binfmt_bits bits;
  uint64 base;      /* preferred load address of a PE image, else 0 */
  int (*next_section)(const struct binfmt_file*, size_t*, binfmt_section*);
  int (*next_symbol)(const struct binfmt_file*, size_t*, binfmt_symbol*);
  int (*next_needed)(const struct binfmt_file*, size_t*, const char**, size_t*);
  int (*next_import)(const struct binfmt_file*, size_t*, binfmt_import*);
  int (*next_export)(const struct binfmt_file*, size_t*, binfmt_symbol*);
  int (*next_field)(const struct binfmt_file*, size_t*, binfmt_field*);
  int (*next_directory)(const struct binfmt_file*, size_t*, binfmt_section*);
  int (*next_segment)(const struct binfmt_file*, size_t*, binfmt_segment*);
  int (*next_dynamic)(const struct binfmt_file*, size_t*, binfmt_dynamic*);
  int (*next_record)(const struct binfmt_file*, size_t*, binfmt_record*);
  int (*next_aux)(const struct binfmt_file*, const binfmt_record*, size_t*, binfmt_field*);
  int (*next_line)(const struct binfmt_file*, size_t*, binfmt_line*);
} binfmt_file;

/* maps filename and calls binfmt_init() on it, 0 on success, -1 on error
   release with binfmt_close() */
int binfmt_open(binfmt_file*, const char* filename);

/* unmaps a file opened by binfmt_open() */
void binfmt_close(binfmt_file*);

/* tells the format of an image in memory, 0 on success, -1 (EINVAL) when
   it is no intact ELF, PE, COFF, OMF or Mach-O */
int binfmt_init(binfmt_file*, const void* base, size_t size);

/* like binfmt_init() for one format only, links nothing of the others */
int binfmt_init_elf(binfmt_file*, const void* base, size_t size);
int binfmt_init_pe(binfmt_file*, const void* base, size_t size);
int binfmt_init_coff(binfmt_file*, const void* base, size_t size);
int binfmt_init_omf(binfmt_file*, const void* base, size_t size);
int binfmt_init_macho(binfmt_file*, const void* base, size_t size);

/* reads the section at *cursor (start with 0) and advances it
   returns 1, 0 at the end, -1 (ENOSYS) when there is no reader */
int binfmt_next_section(const binfmt_file*, size_t* cursor, binfmt_section*);

/* reads the symbol at *cursor (start with 0) and advances it
   returns 1, 0 at the end, -1 (ENOSYS) when there is no reader */
int binfmt_next_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

/* reads the next DT_NEEDED library at *cursor (start with 0) and advances it
   returns 1, 0 at the end (or no dynamic section), -1 (ENOSYS) when unsupported */
int binfmt_next_needed(const binfmt_file*, size_t* cursor, const char** lib, size_t* len);

/* reads the next imported symbol at *cursor (start with 0) and advances it
   returns 1, 0 at the end (or no imports), -1 (ENOSYS) when unsupported */
int binfmt_next_import(const binfmt_file*, size_t* cursor, binfmt_import*);

/* reads the next exported symbol at *cursor (start with 0) and advances it
   returns 1, 0 at the end (or no exports), -1 (ENOSYS) when unsupported */
int binfmt_next_export(const binfmt_file*, size_t* cursor, binfmt_symbol*);

/* reads the next header member at *cursor (start with 0) and advances it
   returns 1, 0 at the end, -1 (ENOSYS) when unsupported */
int binfmt_next_field(const binfmt_file*, size_t* cursor, binfmt_field*);

/* reads the next PE data directory, empty ones included
   returns 1, 0 at the end, -1 (ENOSYS) when the format has none */
int binfmt_next_directory(const binfmt_file*, size_t* cursor, binfmt_section*);

/* the program headers of ELF, the segment commands of Mach-O
   returns 1, 0 at the end, -1 (ENOSYS) for the other formats */
int binfmt_next_segment(const binfmt_file*, size_t* cursor, binfmt_segment*);

/* the entries of the ELF dynamic segment, without the closing DT_NULL
   returns 1, 0 at the end, -1 (ENOSYS) for the other formats */
int binfmt_next_dynamic(const binfmt_file*, size_t* cursor, binfmt_dynamic*);

/* the program interpreter (dynamic linker), 1 if there is one, else 0 */
int binfmt_interp(const binfmt_file*, strview*);

/* the name a library gives itself, 1 if there is one, else 0 */
int binfmt_soname(const binfmt_file*, strview*);

/* names of section types and flag bits, "" and NULL when unknown */
const char* binfmt_section_typename(const binfmt_file*, uint32 type);
const char* binfmt_section_flagname(const binfmt_file*, unsigned bit);

/* the entries of the format's main table: every ELF symbol, every COFF
   symbol table entry, the Mach-O load commands, the OMF records
   returns 1, 0 at the end, -1 (ENOSYS) without a reader */
int binfmt_next_record(const binfmt_file*, size_t* cursor, binfmt_record*);

/* the details of a record: the members of COFF auxiliary entries, the names
   an OMF record holds. start with *cursor = 0 for each record */
int binfmt_next_aux(const binfmt_file*, const binfmt_record*, size_t* cursor, binfmt_field*);

/* the line number entries of COFF and PE */
int binfmt_next_line(const binfmt_file*, size_t* cursor, binfmt_line*);

/* finds the position in the file of a loaded address in the sections
   returns 1, 0 when no bytes of the file are loaded there */
int binfmt_addr2offset(const binfmt_file*, uint64 addr, uint64* offset);

/* finds the address a position in the file is loaded to, the headers of a
   PE image included. Returns 1, 0 when it is not loaded */
int binfmt_offset2addr(const binfmt_file*, uint64 offset, uint64* addr);

/* COFF-specific: reads the symbol at *cursor (start with 0) and advances it
   returns 1, 0 at the end, -1 on error */
int binfmt_coff_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

/* PE-specific: reads the symbol at *cursor (start with 0) and advances it
   returns 1, 0 at the end, -1 on error */
int binfmt_pe_symbol(const binfmt_file*, size_t* cursor, binfmt_symbol*);

#ifdef __cplusplus
}
#endif
#endif
/** @} */
