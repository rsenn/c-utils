#include "unit_test.h"
#include "../lib/binfmt.h"
#include "../lib/byte.h"
#include "../lib/pe.h"
#include <errno.h>

#define IMG 1024

/* a PE32 image with a .text, a .bss and a section with a long name */
static size_t
build_pe(unsigned char* x) {
  pe_dos_header* dos = (pe_dos_header*)x;
  pe32_nt_headers* nt = (pe32_nt_headers*)(x + 64);
  pe_section_header* sec = (pe_section_header*)(x + 64 + sizeof(pe32_nt_headers));

  byte_zero(x, IMG);

  dos->e_magic = 0x5a4d;
  dos->e_lfanew = 64;
  nt->signature = PE_NT_SIGNATURE;
  nt->coff_header.machine = 0x14c;
  nt->coff_header.number_of_sections = 3;
  nt->coff_header.size_of_optional_header = sizeof(pe32_opt_header);
  nt->coff_header.pointer_to_symbol_table = 768;
  nt->optional_header.magic = PE_MAGIC_PE32;
  nt->optional_header.image_base = 0x400000;

  byte_copy(sec[0].name, 5, ".text");
  sec[0].virtual_size = 0x100;
  sec[0].virtual_address = 0x1000;
  sec[0].size_of_raw_data = 0x200;
  sec[0].pointer_to_raw_data = 512;
  sec[0].characteristics = 0x60000020;

  byte_copy(sec[1].name, 4, ".bss");
  sec[1].virtual_size = 0x80;
  sec[1].virtual_address = 0x2000;
  sec[1].characteristics = 0xc0000080;

  byte_copy(sec[2].name, 2, "/4");
  sec[2].virtual_address = 0x3000;
  sec[2].characteristics = 0x40000000;

  byte_copy(x + 768 + 4, 12, ".debug_info");
  return IMG;
}

/* pe_check() does not look at the symbol table: a name at the end of the
   string table without its NUL stops there */
TEST(test_binfmt_pe_name_bounds) {
  unsigned char x[IMG];
  size_t n = build_pe(x), i = 0;
  pe32_nt_headers* nt = (pe32_nt_headers*)(x + 64);
  binfmt_file bf;
  binfmt_symbol s;

  /* one external symbol named by offset 4, then the string table "abcd"
     followed by bytes that are not part of it */
  nt->coff_header.number_of_symbols = 1;
  byte_zero(x + 768, 32);
  x[768 + 4] = 4;
  x[768 + 16] = 2;
  byte_copy(x + 786, 10, "\10\0\0\0abcdxx");

  ASSERT_EQ(0, binfmt_init_pe(&bf, x, n));
  ASSERT_EQ(1, binfmt_next_symbol(&bf, &i, &s));
  ASSERT_EQ(4, s.name.len);
}

/*
 * int binfmt_open(binfmt_file*, const char* filename);
 * void binfmt_close(binfmt_file*);
 */
TEST(test_binfmt_open) {
  binfmt_file bf;

#ifdef __linux__
  /* maps the running executable, which starts with the ELF magic */
  ASSERT_EQ(0, binfmt_open(&bf, "/proc/self/exe"));
  ASSERT_NE(NULL, bf.baseaddr);
  ASSERT_NE(0, bf.filesize);
  ASSERT_EQ(0x7f, bf.baseaddr[0]);
  ASSERT_EQ(ELF, bf.type);
  ASSERT_EQ(sizeof(void*) == 8 ? B64 : B32, bf.bits);
  binfmt_close(&bf);
  ASSERT_EQ(NULL, bf.baseaddr);
  binfmt_close(&bf);
#endif
  ASSERT_EQ(-1, binfmt_open(&bf, "test_binfmt.nonexistent"));
  ASSERT_EQ(NULL, bf.baseaddr);

  /* a file which is no binary */
  ASSERT_EQ(-1, binfmt_open(&bf, __FILE__));
  ASSERT_EQ(EINVAL, errno);
  ASSERT_EQ(NULL, bf.baseaddr);
}

/*
 * int binfmt_next_section(const binfmt_file*, size_t*, binfmt_section*);
 */
TEST(test_binfmt_sections_elf) {
#ifdef __linux__
  binfmt_file bf;
  binfmt_section s;
  size_t i = 0;
  int text = 0, bss = 0;

  ASSERT_EQ(0, binfmt_open(&bf, "/proc/self/exe"));

  while(binfmt_next_section(&bf, &i, &s) == 1) {
    ASSERT_GT(bf.filesize + 1, s.offset + s.filesize);

    if(s.name.len == 5 && byte_equal(s.name.str, 5, ".text")) {
      ASSERT_EQ(BINFMT_R | BINFMT_X, s.flags);
      ASSERT_EQ(s.size, s.filesize);
      text = 1;
    } else if(s.name.len == 4 && byte_equal(s.name.str, 4, ".bss")) {
      ASSERT_EQ(BINFMT_R | BINFMT_W | BINFMT_BSS, s.flags);
      ASSERT_EQ(0, s.filesize);
      bss = 1;
    }
  }

  ASSERT_EQ(1, text);
  ASSERT_EQ(1, bss);
  ASSERT_EQ(0, binfmt_next_section(&bf, &i, &s));
  binfmt_close(&bf);
#endif
}

TEST(test_binfmt_sections_pe) {
  unsigned char x[IMG];
  size_t n = build_pe(x), i = 0;
  binfmt_file bf;
  binfmt_section s;

  ASSERT_EQ(0, binfmt_init(&bf, x, n));
  ASSERT_EQ(PE, bf.type);
  ASSERT_EQ(B32, bf.bits);

  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(5, s.name.len);
  ASSERT_EQ(0x401000, s.addr);
  ASSERT_EQ(0x100, s.size);
  ASSERT_EQ(0x100, s.filesize);
  ASSERT_EQ(512, s.offset);
  ASSERT_EQ(BINFMT_R | BINFMT_X, s.flags);

  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(0x80, s.size);
  ASSERT_EQ(0, s.filesize);
  ASSERT_EQ(BINFMT_R | BINFMT_W | BINFMT_BSS, s.flags);

  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(11, s.name.len);
  ASSERT_EQ(1, byte_equal(s.name.str, 11, ".debug_info"));

  ASSERT_EQ(0, binfmt_next_section(&bf, &i, &s));

  /* a string table outside the file leaves the short name */
  ((pe32_nt_headers*)(x + 64))->coff_header.pointer_to_symbol_table = 0xffffff00;
  i = 2;
  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(2, s.name.len);
}

TEST(test_binfmt_init) {
  unsigned char x[IMG];
  size_t n = build_pe(x), i = 0;
  binfmt_file bf;
  binfmt_section s;

  ASSERT_EQ(-1, binfmt_init_elf(&bf, x, n));
  ASSERT_EQ(0, binfmt_init_pe(&bf, x, n));
  ASSERT_EQ(-1, binfmt_init(&bf, x, 20));
  ASSERT_EQ(EINVAL, errno);

  /* an empty 64 bit Mach-O has no sections */
  byte_zero(x, IMG);
  *(uint32*)x = 0xfeedfacf;
  ASSERT_EQ(0, binfmt_init(&bf, x, IMG));
  ASSERT_EQ(MACH_O, bf.type);
  ASSERT_EQ(0, binfmt_next_section(&bf, &i, &s));

  /* the load commands it announces are not there */
  ((uint32*)x)[4] = 1;
  ASSERT_EQ(-1, binfmt_init(&bf, x, IMG));
  ASSERT_EQ(EINVAL, errno);
}

TEST(test_binfmt_symbols) {
  unsigned char x[IMG];
  size_t n = build_pe(x), i = 0;
  binfmt_file bf;
  binfmt_symbol sym;

  ASSERT_EQ(0, binfmt_init(&bf, x, n));
  ASSERT_EQ(0, binfmt_next_symbol(&bf, &i, &sym));

#ifdef __linux__
  i = 0;
  int found_name = 0;
  ASSERT_EQ(0, binfmt_open(&bf, "/proc/self/exe"));
  while(binfmt_next_symbol(&bf, &i, &sym) == 1) {
    if(sym.name.len > 0 && sym.name.str)
      found_name = 1;
  }
  ASSERT_EQ(1, found_name);
  ASSERT_EQ(0, binfmt_next_symbol(&bf, &i, &sym));
  binfmt_close(&bf);
#endif
}

static void
put16(unsigned char* p, unsigned v) {
  p[0] = v;
  p[1] = v >> 8;
}

static void
put32(unsigned char* p, uint32 v) {
  put16(p, v);
  put16(p + 2, v >> 16);
}

/* one code section of four bytes and one external symbol in it, at value 2 */
static size_t
build_microchip(unsigned char* x) {
  unsigned char *sec = x + 38, *sym = x + 82;

  byte_zero(x, IMG);
  put16(x, 0x1240);
  put16(x + 2, 1);
  put32(x + 8, 82);
  put32(x + 12, 1);
  put16(x + 16, 18);
  put16(x + 20, 0x5678);
  put32(x + 30, 14); /* ROM width of a PIC16 */

  byte_copy(sec, 4, "code");
  put32(sec + 8, 0x10);
  put32(sec + 12, 0x10);
  put32(sec + 16, 4);
  put32(sec + 20, 78);
  put32(sec + 36, 0x20);

  byte_copy(sym, 4, "main");
  put32(sym + 8, 2);
  put16(sym + 12, 1);
  sym[18] = 2;
  put32(x + 102, 4);
  return 106;
}

/* a bigobj of the same shape, for AMD64 */
static size_t
build_bigobj(unsigned char* x) {
  static const unsigned char id[16] = {0xc7, 0xa1, 0xba, 0xd1, 0xee, 0xba, 0xa9, 0x4b,
                                       0xaf, 0x20, 0xfa, 0xf6, 0x6a, 0xa4, 0xdc, 0xb8};
  unsigned char *sec = x + 56, *sym = x + 100;

  byte_zero(x, IMG);
  put16(x + 2, 0xffff);
  put16(x + 4, 2);
  put16(x + 6, 0x8664);
  byte_copy(x + 12, 16, id);
  put32(x + 44, 1);
  put32(x + 48, 100);
  put32(x + 52, 1);

  byte_copy(sec, 5, ".text");
  put32(sec + 16, 4);
  put32(sec + 20, 96);
  put32(sec + 36, 0x60000020);

  byte_copy(sym, 4, "main");
  put32(sym + 12, 1);
  put16(sym + 16, 0x20);
  sym[18] = 2;
  put32(x + 120, 4);
  return 124;
}

TEST(test_binfmt_coff_microchip) {
  unsigned char x[IMG];
  size_t n = build_microchip(x), i = 0;
  binfmt_file bf;
  binfmt_section s;
  binfmt_symbol sym;

  ASSERT_EQ(0, binfmt_init(&bf, x, n));
  ASSERT_EQ(COFF, bf.type);
  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(0x20, s.addr); /* program words become bytes */
  ASSERT_EQ(4, s.size);
  ASSERT_EQ(BINFMT_R | BINFMT_X, s.flags);
  i = 0;
  ASSERT_EQ(1, binfmt_next_symbol(&bf, &i, &sym));
  ASSERT_EQ(4, sym.value);
  ASSERT_EQ(0, byte_diff(sym.name.str, 4, "main"));
  ASSERT_EQ(-1, binfmt_init_coff(&bf, x, 60));
}

TEST(test_binfmt_coff_bigobj) {
  unsigned char x[IMG];
  size_t n = build_bigobj(x), i = 0;
  binfmt_file bf;
  binfmt_section s;
  binfmt_symbol sym;

  ASSERT_EQ(0, binfmt_init(&bf, x, n));
  ASSERT_EQ(COFF, bf.type);
  ASSERT_EQ(B64, bf.bits);
  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(4, s.size);
  ASSERT_EQ(96, s.offset);
  i = 0;
  ASSERT_EQ(1, binfmt_next_symbol(&bf, &i, &sym));
  ASSERT_EQ(1, sym.section);
  ASSERT_EQ(-1, binfmt_init_coff(&bf, x, 80));
}

/*
 * int binfmt_init_omf(binfmt_file*, const void*, size_t);
 */
TEST(test_binfmt_omf) {
  /* THEADR "a", LNAMES "CODE" "_BSS" "BSS", SEGDEF of 16 bytes CODE CODE,
     SEGDEF of 32 bytes _BSS BSS, MODEND */
  static const unsigned char obj[] = {0x80, 3,   0,   1,   'a', 0,    0x96, 15,   0,   4,   'C', 'O',  'D', 'E', 4,
                                      '_',  'B', 'S', 'S', 3,   'B',  'S',  'S',  0,   0x98, 7,   0,    0x28, 16, 0,
                                      1,    1,   1,   0,   0x98, 7,   0,    0x48, 32,  0,    2,   3,    1,   0,   0x8a,
                                      2,    0,   0,   0};
  binfmt_file bf;
  binfmt_section s;
  size_t i = 0;

  ASSERT_EQ(0, binfmt_init(&bf, obj, sizeof(obj)));
  ASSERT_EQ(OMF, bf.type);
  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(4, s.name.len);
  ASSERT_EQ(0, byte_diff(s.name.str, 4, "CODE"));
  ASSERT_EQ(16, s.size);
  ASSERT_EQ(1, s.index);
  ASSERT_EQ(BINFMT_R | BINFMT_X, s.flags);
  ASSERT_EQ(1, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(32, s.size);
  ASSERT_EQ(BINFMT_R | BINFMT_W | BINFMT_BSS, s.flags);
  ASSERT_EQ(0, binfmt_next_section(&bf, &i, &s));
  ASSERT_EQ(-1, binfmt_init_omf(&bf, obj, 20));
}

/* the load commands of a Mach-O that links one dylib */
TEST(test_binfmt_macho_dylib) {
  uint64 img[18];
  uint8* x = (uint8*)img;
  uint32* w = (uint32*)img;
  binfmt_file bf;
  binfmt_import imp;
  binfmt_symbol sym;
  const char* lib;
  size_t len, i = 0;

  byte_zero(img, sizeof(img));

  w[0] = 0xfeedfacf; /* mach_header_64 */
  w[3] = 2;          /* MH_EXECUTE */
  w[4] = 2;          /* ncmds */
  w[5] = 64;         /* sizeofcmds */
  w[6] = 0x80;       /* MH_TWOLEVEL */

  w[8] = 0xc; /* LC_LOAD_DYLIB */
  w[9] = 40;
  w[10] = 24; /* offset of the name */
  byte_copy(x + 56, 11, "libx.dylib");

  w[18] = 0x2; /* LC_SYMTAB */
  w[19] = 24;
  w[20] = 96;  /* symoff */
  w[21] = 2;   /* nsyms */
  w[22] = 128; /* stroff */
  w[23] = 11;  /* strsize */

  w[24] = 1; /* _ext: N_EXT, undefined, library ordinal 1 */
  x[100] = 0x01;
  x[103] = 1;
  w[28] = 6; /* _abs: N_ABS | N_EXT, value 5 */
  x[116] = 0x03;
  x[120] = 5;
  byte_copy(x + 128, 11, "\0_ext\0_abs");

  ASSERT_EQ(0, binfmt_init(&bf, img, sizeof(img)));
  ASSERT_EQ(MACH_O, bf.type);

  ASSERT_EQ(1, binfmt_next_needed(&bf, &i, &lib, &len));
  ASSERT_EQ(10, len);
  ASSERT_EQ(0, byte_diff(lib, 10, "libx.dylib"));
  ASSERT_EQ(0, binfmt_next_needed(&bf, &i, &lib, &len));

  i = 0;
  ASSERT_EQ(1, binfmt_next_import(&bf, &i, &imp));
  ASSERT_EQ(10, imp.lib.len);
  ASSERT_EQ(4, imp.name.len);
  ASSERT_EQ(0, byte_diff(imp.name.str, 4, "_ext"));
  ASSERT_EQ(0, binfmt_next_import(&bf, &i, &imp));

  i = 0;
  ASSERT_EQ(1, binfmt_next_export(&bf, &i, &sym));
  ASSERT_EQ(0, byte_diff(sym.name.str, 4, "_abs"));
  ASSERT_EQ(0, sym.section);
  ASSERT_EQ(5, sym.value);
  ASSERT_EQ(0, binfmt_next_export(&bf, &i, &sym));
}

#define RUN_BINFMT_TESTS() \
  RUN(test_binfmt_macho_dylib); \
  RUN(test_binfmt_coff_microchip); \
  RUN(test_binfmt_coff_bigobj); \
  RUN(test_binfmt_omf); \
  RUN(test_binfmt_open); \
  RUN(test_binfmt_sections_elf); \
  RUN(test_binfmt_sections_pe); \
  RUN(test_binfmt_init); \
  RUN(test_binfmt_symbols); \
  RUN(test_binfmt_pe_name_bounds)

TESTS(binfmt) { RUN_BINFMT_TESTS(); }
