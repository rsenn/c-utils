#include "unit_test.h"
#include "../lib/macho.h"
#include "../lib/byte.h"
#include "../lib/str.h"

#define IMG 1024

/*
 * The layout in bytes, 32 bit on the left, 64 bit on the right:
 *   header                  0   / 0
 *   LC_SEGMENT              28  / 32
 *   LC_LOAD_DYLIB           152 / 184   (cmdsize 40, dylib.name.offset 24 -> "libone.dylib\0")
 *   LC_SYMTAB               192 / 224
 *   strings                 216 / 248:  "" 0, "_fn" 1, "_ext" 5, "a" 10
 *   symtab (2 entries)      232 / 264
 */

static size_t
build_32(uint8* x) {
  macho_mach_header* h = (macho_mach_header*)x;
  macho_segment_command* segment = (macho_segment_command*)(x + 28);
  macho_section* section = (macho_section*)(segment + 1);
  macho_dylib_command* dylib = (macho_dylib_command*)(x + 152);
  macho_symtab_command* symtab = (macho_symtab_command*)(x + 192);
  macho_nlist* sym = (macho_nlist*)(x + 232);
  char* strings = (char*)(x + 216);

  byte_zero(x, IMG);

  h->magic = MACHO_MH_MAGIC;
  h->cputype = MACHO_CPU_TYPE_I386;
  h->filetype = MACHO_MH_OBJECT;
  h->ncmds = 3;
  h->sizeofcmds = (56 + sizeof(macho_section)) + 40 + sizeof(macho_symtab_command);

  segment->cmd = MACHO_LC_SEGMENT;
  segment->cmdsize = 56 + sizeof(macho_section);
  byte_copy(segment->segname, 6, "__TEXT");
  segment->vmaddr = 0x1000;
  segment->vmsize = 0x200;
  segment->fileoff = 0;
  segment->filesize = 0x40;
  segment->maxprot = 7;
  segment->initprot = 5;
  segment->nsects = 1;

  byte_copy(section->sectname, 6, "__text");
  byte_copy(section->segname, 6, "__TEXT");
  section->addr = 0x1000;
  section->size = 0x20;
  section->offset = 0x40;
  section->flags = MACHO_S_REGULAR;

  dylib->cmd = MACHO_LC_LOAD_DYLIB;
  dylib->cmdsize = 40;
  dylib->dylib.name.offset = 24;
  byte_copy((char*)dylib + 24, 13, "libone.dylib");

  symtab->cmd = MACHO_LC_SYMTAB;
  symtab->cmdsize = 24;
  symtab->symoff = 232;
  symtab->nsyms = 2;
  symtab->stroff = 216;
  symtab->strsize = 12;

  byte_copy(strings + 1, 3, "_fn");
  byte_copy(strings + 5, 4, "_ext");
  byte_copy(strings + 10, 1, "a");

  /* _ext, undefined external */
  sym[0].n_strx = 5;
  sym[0].n_type = MACHO_N_UNDF | MACHO_N_EXT;
  sym[0].n_value = 0;

  /* _fn, defined in section 1 */
  sym[1].n_strx = 1;
  sym[1].n_type = MACHO_N_SECT | MACHO_N_EXT;
  sym[1].n_sect = 1;
  sym[1].n_value = 0x1000;
  return IMG;
}

static size_t
build_64(uint8* x) {
  macho_mach_header_64* h = (macho_mach_header_64*)x;
  macho_segment_command_64* segment = (macho_segment_command_64*)(x + 32);
  macho_section_64* section = (macho_section_64*)(segment + 1);
  macho_dylib_command* dylib = (macho_dylib_command*)(x + 184);
  macho_symtab_command* symtab = (macho_symtab_command*)(x + 224);
  macho_nlist_64* sym = (macho_nlist_64*)(x + 264);
  char* strings = (char*)(x + 248);

  byte_zero(x, IMG);

  h->magic = MACHO_MH_MAGIC_64;
  h->cputype = MACHO_CPU_TYPE_X86_64;
  h->filetype = MACHO_MH_OBJECT;
  h->ncmds = 3;
  h->sizeofcmds = (72 + sizeof(macho_section_64)) + 40 + sizeof(macho_symtab_command);

  segment->cmd = MACHO_LC_SEGMENT_64;
  segment->cmdsize = 72 + sizeof(macho_section_64);
  byte_copy(segment->segname, 6, "__TEXT");
  segment->vmaddr = 0x1000;
  segment->vmsize = 0x200;
  segment->fileoff = 0;
  segment->filesize = 0x40;
  segment->maxprot = 7;
  segment->initprot = 5;
  segment->nsects = 1;

  byte_copy(section->sectname, 6, "__text");
  byte_copy(section->segname, 6, "__TEXT");
  section->addr = 0x1000;
  section->size = 0x20;
  section->offset = 0x40;
  section->flags = MACHO_S_REGULAR;

  dylib->cmd = MACHO_LC_LOAD_DYLIB;
  dylib->cmdsize = 40;
  dylib->dylib.name.offset = 24;
  byte_copy((char*)dylib + 24, 13, "libone.dylib");

  symtab->cmd = MACHO_LC_SYMTAB;
  symtab->cmdsize = 24;
  symtab->symoff = 264;
  symtab->nsyms = 2;
  symtab->stroff = 248;
  symtab->strsize = 12;

  byte_copy(strings + 1, 3, "_fn");
  byte_copy(strings + 5, 4, "_ext");
  byte_copy(strings + 10, 1, "a");

  /* _ext, undefined external */
  sym[0].n_strx = 5;
  sym[0].n_type = MACHO_N_UNDF | MACHO_N_EXT;
  sym[0].n_value = 0;

  /* _fn, defined in section 1 */
  sym[1].n_strx = 1;
  sym[1].n_type = MACHO_N_SECT | MACHO_N_EXT;
  sym[1].n_sect = 1;
  sym[1].n_value = 0x1000;
  return IMG;
}

/*
 * const char* macho_check(const void*, size_t);
 * int macho_bits(const void*);
 * size_t macho_header_size(const void*);
 */
TEST(test_macho_check) {
  uint8 x[IMG];
  size_t n;

  n = build_32(x);
  ASSERT_EQ(NULL, macho_check(x, n));
  ASSERT_EQ(32, macho_bits(x));
  ASSERT_EQ(sizeof(macho_mach_header), macho_header_size(x));

  n = build_64(x);
  ASSERT_EQ(NULL, macho_check(x, n));
  ASSERT_EQ(64, macho_bits(x));
  ASSERT_EQ(sizeof(macho_mach_header_64), macho_header_size(x));

  ASSERT_NE(NULL, macho_check(NULL, IMG));
  ASSERT_EQ(0, macho_bits(NULL));
  ASSERT_EQ(0, macho_header_size(NULL));
  ASSERT_NE(NULL, macho_check(x, 20));
  ASSERT_NE(NULL, macho_check(x, 100));

  byte_zero(x, IMG);
  ASSERT_NE(NULL, macho_check(x, IMG));
  ASSERT_EQ(0, macho_bits(x));

  *(uint32*)x = MACHO_FAT_MAGIC;
  ASSERT_EQ(0, macho_bits(x));
  ASSERT_NE(NULL, macho_check(x, IMG));

  *(uint32*)x = MACHO_MH_CIGAM;
  ASSERT_EQ(0, macho_bits(x));
  ASSERT_NE(NULL, macho_check(x, IMG));
}

TEST(test_macho_check_range) {
  uint8 x[IMG];
  macho_mach_header* h = (macho_mach_header*)x;
  size_t n = build_32(x);

  h->sizeofcmds = IMG;
  ASSERT_NE(NULL, macho_check(x, n));
  h->sizeofcmds = (56 + sizeof(macho_section)) + 40 + sizeof(macho_symtab_command);

  h->ncmds = 4;
  ASSERT_NE(NULL, macho_check(x, n));
  h->ncmds = 3;

  /* a command that runs past the load commands */
  ((macho_load_command*)(x + 152))->cmdsize = 100;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_load_command*)(x + 152))->cmdsize = 40;

  /* a section that runs out of the file */
  ((macho_section*)(x + 28 + 56))->offset = 0x800;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_section*)(x + 28 + 56))->offset = 0x40;

  /* a truncated symbol table command */
  ((macho_load_command*)(x + 192))->cmdsize = 20;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_load_command*)(x + 192))->cmdsize = 24;

  /* the symbol table outside the file */
  ((macho_symtab_command*)(x + 192))->symoff = 1020;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_symtab_command*)(x + 192))->symoff = 232;

  /* a symbol name outside the string table */
  ((macho_nlist*)(x + 232))->n_strx = 24;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_nlist*)(x + 232))->n_strx = 5;

  /* a string table that does not end */
  x[216 + 11] = 'x';
  ASSERT_NE(NULL, macho_check(x, n));
  x[216 + 11] = 0;

  /* a dylib name outside the load command */
  ((macho_dylib_command*)(x + 152))->dylib.name.offset = 40;
  ASSERT_NE(NULL, macho_check(x, n));
  ((macho_dylib_command*)(x + 152))->dylib.name.offset = 24;

  /* a dylib name not terminated inside the command */
  byte_copy(x + 152 + 24, 16, "1234567890123456");
  ASSERT_NE(NULL, macho_check(x, n));
  byte_copy(x + 152 + 24, 16, "libone.dylib\0\0\0");

  /* the 64 bit build is consistent too */
  build_64(x);
  ASSERT_EQ(NULL, macho_check(x, n));

  /* a 64 bit header needs 32 bytes */
  ASSERT_NE(NULL, macho_check(x, 30));

  /* zerofill sections take no bytes in the file */
  ((macho_section_64*)(x + 32 + 72))->offset = 0x800;
  ((macho_section_64*)(x + 32 + 72))->flags = MACHO_S_THREAD_LOCAL_ZEROFILL;
  ASSERT_EQ(NULL, macho_check(x, n));
  ((macho_section_64*)(x + 32 + 72))->flags = MACHO_S_REGULAR;

  /* a 64 bit section that runs out of the file */
  ((macho_section_64*)(x + 32 + 72))->offset = 0x800;
  ASSERT_NE(NULL, macho_check(x, n));
}

/*
 * const macho_load_command* macho_next_command(const void*, size_t);
 * const macho_load_command* macho_find_command(const void*, uint32);
 */
TEST(test_macho_commands) {
  uint8 x[IMG];
  const macho_load_command* cmd;
  size_t n = build_32(x);

  cmd = macho_next_command(x, 0);
  ASSERT_EQ(MACHO_LC_SEGMENT, cmd->cmd);
  ASSERT_EQ(56 + sizeof(macho_section), cmd->cmdsize);

  cmd = macho_next_command(x, 1);
  ASSERT_EQ(MACHO_LC_LOAD_DYLIB, cmd->cmd);
  ASSERT_EQ(40, cmd->cmdsize);

  cmd = macho_next_command(x, 2);
  ASSERT_EQ(MACHO_LC_SYMTAB, cmd->cmd);

  ASSERT_EQ(NULL, macho_next_command(x, 3));
  ASSERT_EQ(NULL, macho_next_command(x, 4));

  ASSERT_EQ(x + 152, macho_find_command(x, MACHO_LC_LOAD_DYLIB));
  ASSERT_EQ(x + 192, macho_find_command(x, MACHO_LC_SYMTAB));
  ASSERT_EQ(NULL, macho_find_command(x, MACHO_LC_ID_DYLIB));

  build_64(x);
  cmd = macho_next_command(x, 0);
  ASSERT_EQ(MACHO_LC_SEGMENT_64, cmd->cmd);
  ASSERT_EQ(72 + sizeof(macho_section_64), cmd->cmdsize);
  ASSERT_EQ(NULL, macho_next_command(x, 3));
  ASSERT_EQ(x + 184, macho_find_command(x, MACHO_LC_LOAD_DYLIB));
  ASSERT_EQ(x + 224, macho_find_command(x, MACHO_LC_SYMTAB));
}

/*
 * size_t macho_section_count(const void*);
 * int macho_get_section(const void*, size_t, macho_section_rec*);
 */
TEST(test_macho_sections) {
  uint8 x[IMG];
  macho_section_rec s;
  size_t n = build_32(x);

  ASSERT_EQ(1, macho_section_count(x));
  ASSERT_EQ(1, macho_get_section(x, 0, &s));
  ASSERT_EQ(6, s.sectname.len);
  ASSERT_EQ(0, str_diffn(s.sectname.str, "__text", 7));
  ASSERT_EQ(6, s.segname.len);
  ASSERT_EQ(0, str_diffn(s.segname.str, "__TEXT", 7));
  ASSERT_EQ(0x1000, s.addr);
  ASSERT_EQ(0x20, s.size);
  ASSERT_EQ(0x40, s.offset);
  ASSERT_EQ(MACHO_S_REGULAR, s.flags & MACHO_SECTION_TYPE);
  ASSERT_EQ(5, s.initprot);
  ASSERT_EQ(0, macho_get_section(x, 1, &s));

  /* a name of 16 bytes has no NUL */
  byte_copy(x + 28 + 56, 16, "__0123456789abcd");
  ASSERT_EQ(1, macho_get_section(x, 0, &s));
  ASSERT_EQ(16, s.sectname.len);

  build_64(x);
  ASSERT_EQ(1, macho_section_count(x));
  ASSERT_EQ(1, macho_get_section(x, 0, &s));
  ASSERT_EQ(0x1000, s.addr);
  ASSERT_EQ(0x20, s.size);
  ASSERT_EQ(0x40, s.offset);
  ASSERT_EQ(5, s.initprot);
  ASSERT_EQ(0, macho_get_section(x, 1, &s));
}

/*
 * size_t macho_symbol_count(const void*);
 * int macho_get_symbol(const void*, size_t, macho_symbol_rec*);
 */
TEST(test_macho_symbols) {
  uint8 x[IMG];
  macho_symbol_rec sym;
  size_t n = build_32(x);

  ASSERT_EQ(2, macho_symbol_count(x));

  ASSERT_EQ(1, macho_get_symbol(x, 0, &sym));
  ASSERT_EQ(4, sym.name.len);
  ASSERT_EQ(0, str_diffn(sym.name.str, "_ext", 5));
  ASSERT_EQ(MACHO_N_UNDF | MACHO_N_EXT, sym.type);
  ASSERT_EQ(0, sym.sect);
  ASSERT_EQ(0, sym.value);

  ASSERT_EQ(1, macho_get_symbol(x, 1, &sym));
  ASSERT_EQ(3, sym.name.len);
  ASSERT_EQ(0, str_diffn(sym.name.str, "_fn", 4));
  ASSERT_EQ(MACHO_N_SECT | MACHO_N_EXT, sym.type);
  ASSERT_EQ(1, sym.sect);
  ASSERT_EQ(0x1000, sym.value);

  ASSERT_EQ(0, macho_get_symbol(x, 2, &sym));

  build_64(x);
  ASSERT_EQ(2, macho_symbol_count(x));
  ASSERT_EQ(1, macho_get_symbol(x, 1, &sym));
  ASSERT_EQ(3, sym.name.len);
  ASSERT_EQ(0, str_diffn(sym.name.str, "_fn", 4));
  ASSERT_EQ(MACHO_N_SECT | MACHO_N_EXT, sym.type);
  ASSERT_EQ(1, sym.sect);
  ASSERT_EQ(0x1000, sym.value);
  ASSERT_EQ(0, macho_get_symbol(x, 2, &sym));
}

/*
 * const char* macho_dylib_name(const void*, uint32);
 */
TEST(test_macho_dylib) {
  uint8 x[IMG];
  size_t n = build_32(x);

  ASSERT_EQ(0, str_diffn(macho_dylib_name(x, 1), "libone.dylib", 13));
  ASSERT_EQ(NULL, macho_dylib_name(x, 2));
  ASSERT_EQ(NULL, macho_dylib_name(x, 0));

  build_64(x);
  ASSERT_EQ(0, str_diffn(macho_dylib_name(x, 1), "libone.dylib", 13));
  ASSERT_EQ(NULL, macho_dylib_name(x, 2));
}

#define RUN_MACHO_TESTS() \
  RUN(test_macho_check); \
  RUN(test_macho_check_range); \
  RUN(test_macho_commands); \
  RUN(test_macho_sections); \
  RUN(test_macho_symbols); \
  RUN(test_macho_dylib)

TESTS(macho) { RUN_MACHO_TESTS(); }
