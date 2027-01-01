/* bincut writes the raw bytes of one part of a binary to stdout */
#include "../../lib/unix.h"
#include "../../lib/buffer.h"
#include "../../lib/binfmt.h"
#include "../../lib/byte.h"
#include "../../lib/str.h"
#include "../../lib/scan.h"
#include "../../lib/errmsg.h"

static void
usage(const char* av0) {
  buffer_putm_internal(buffer_1,
                       "Usage: ",
                       str_basename(av0),
                       " [-n] -H|-s SECTION|-f SYMBOL <file>\n",
                       "\n",
                       "Writes the bytes of one part of an ELF, PE, COFF or Mach-O file.\n",
                       "\n",
                       "Options:\n",
                       "\n",
                       "  -H, --header           The headers in front of the first section\n",
                       "  -s, --section NAME|#N  A section, by name or by number\n",
                       "  -f, --function SYMBOL  A function or other defined symbol\n",
                       "  -n, --no-data          Print: offset size address bits\n",
                       "\n",
                       "Example: ",
                       str_basename(av0),
                       " -f main a.out | ndisasm -b 64 -\n",
                       NULL);
  buffer_flush(buffer_1);
}

/* the section with this number, 1 when found */
static int
section_index(const binfmt_file* bf, unsigned index, binfmt_section* sec) {
  size_t cursor = 0;

  while(binfmt_next_section(bf, &cursor, sec) == 1)
    if(sec->index == index)
      return 1;

  return 0;
}

/* the section called name, or numbered N for "#N" */
static int
find_section(const binfmt_file* bf, const char* name, binfmt_section* sec) {
  size_t cursor = 0, len = str_len(name);
  unsigned index;

  if(name[0] == '#' && name[1] && scan_uint(name + 1, &index) == len - 1)
    return section_index(bf, index, sec);

  while(binfmt_next_section(bf, &cursor, sec) == 1)
    if(sec->name.len == len && byte_equal(sec->name.str, len, name))
      return 1;

  return 0;
}

/* the section of a symbol: by its number, else by its address */
static int
symbol_section(const binfmt_file* bf, const binfmt_symbol* sym, binfmt_section* sec) {
  size_t cursor = 0;

  if(sym->section)
    return section_index(bf, sym->section, sec);

  while(binfmt_next_section(bf, &cursor, sec) == 1)
    if(sec->addr && sym->value >= sec->addr && sym->value - sec->addr < sec->size)
      return 1;

  return 0;
}

typedef int next_fn(const binfmt_file*, size_t*, binfmt_symbol*);

/* the symbol and export tables, a stripped library has only the latter */
static next_fn* const tables[] = {binfmt_next_symbol, binfmt_next_export};

/* the first defined symbol called name and its section */
static int
find_symbol(const binfmt_file* bf, const char* name, binfmt_symbol* sym, binfmt_section* sec) {
  size_t len = str_len(name);
  int i;

  for(i = 0; i < 2; i++) {
    size_t cursor = 0;

    while(tables[i](bf, &cursor, sym) == 1)
      if(!(sym->flags & BINFMT_UNDEF) && sym->name.len == len && byte_equal(sym->name.str, len, name) &&
         symbol_section(bf, sym, sec))
        return 1;
  }

  return 0;
}

/* where the symbol at value ends: its size, else the next symbol of the same
   section, else the end of the section */
static uint64
symbol_end(const binfmt_file* bf, const binfmt_symbol* of, const binfmt_section* sec) {
  uint64 end = sec->addr + sec->size;
  binfmt_symbol sym;
  binfmt_section other;
  int i;

  if(of->size)
    return of->value + of->size;

  for(i = 0; i < 2; i++) {
    size_t cursor = 0;

    while(tables[i](bf, &cursor, &sym) == 1) {
      if((sym.flags & BINFMT_UNDEF) || sym.value <= of->value || sym.value >= end)
        continue;

      if(sym.section ? sym.section != sec->index : !symbol_section(bf, &sym, &other) || other.index != sec->index)
        continue;

      end = sym.value;
    }
  }

  return end;
}

/* the headers end where the first section with data begins */
static uint64
header_size(const binfmt_file* bf) {
  size_t cursor = 0;
  binfmt_section sec;
  uint64 size = 0;

  while(binfmt_next_section(bf, &cursor, &sec) == 1)
    if(sec.filesize && sec.offset && (!size || sec.offset < size))
      size = sec.offset;

  return size;
}

static void
put_hex(uint64 v) {
  buffer_puts(buffer_1, "0x");
  buffer_putxlonglong0(buffer_1, v, 16);
  buffer_putspace(buffer_1);
}

int
main(int argc, char** argv) {
  const char *section = 0, *symbol = 0, *filename;
  int c, index = 0, header = 0, info = 0, status = 1;
  uint64 offset = 0, size = 0, addr = 0;
  binfmt_file bf;
  binfmt_section sec;
  binfmt_symbol sym;
  struct unix_longopt opts[] = {{"header", 0, NULL, 'H'},
                                {"section", 1, NULL, 's'},
                                {"function", 1, NULL, 'f'},
                                {"no-data", 0, NULL, 'n'},
                                {0, 0, 0, 0}};

  errmsg_iam(argv[0]);

  while((c = unix_getopt_long(argc, argv, "Hs:f:n", opts, &index)) != -1) {
    switch(c) {
      case '\0': break;
      case 'H': header = 1; break;
      case 's': section = unix_optarg; break;
      case 'f': symbol = unix_optarg; break;
      case 'n': info = 1; break;
      default: usage(argv[0]); return 1;
    }
  }

  if(header + !!section + !!symbol != 1 || argc - unix_optind != 1) {
    usage(argv[0]);
    return 1;
  }

  filename = argv[unix_optind];

  if(binfmt_open(&bf, filename)) {
    errmsg_warnsys(filename, (char*)0);
    return 1;
  }

  if(header) {
    if(!(size = header_size(&bf))) {
      errmsg_warn(filename, ": no section data to end the headers", (char*)0);
      goto done;
    }

  } else if(section) {
    if(!find_section(&bf, section, &sec)) {
      errmsg_warn(filename, ": no section ", section, (char*)0);
      goto done;
    }

    if(!sec.filesize && sec.size) {
      errmsg_warn(filename, ": no bytes in the file for section ", section, (char*)0);
      goto done;
    }

    offset = sec.offset;
    size = sec.filesize;
    addr = sec.addr;

  } else {
    uint64 start, end;

    if(!find_symbol(&bf, symbol, &sym, &sec) || sym.value < sec.addr) {
      errmsg_warn(filename, ": no defined symbol ", symbol, (char*)0);
      goto done;
    }

    start = sym.value - sec.addr;
    end = symbol_end(&bf, &sym, &sec) - sec.addr;

    if(start > sec.filesize || end < start || end > sec.filesize) {
      errmsg_warn(filename, ": no bytes in the file for ", symbol, (char*)0);
      goto done;
    }

    offset = sec.offset + start;
    size = end - start;
    addr = sym.value;
  }

  /* subtract, the sum can wrap around */
  if(offset > bf.filesize || size > bf.filesize - offset) {
    errmsg_warn(filename, ": the part lies outside the file", (char*)0);
    goto done;
  }

  if(info) {
    put_hex(offset);
    put_hex(size);
    put_hex(addr);
    buffer_puts(buffer_1, bf.bits == B64 ? "64\n" : "32\n");
  } else {
    buffer_put(buffer_1, (const char*)bf.baseaddr + offset, size);
  }

  if(buffer_flush(buffer_1))
    errmsg_warnsys("write", (char*)0);
  else
    status = 0;

done:
  binfmt_close(&bf);
  return status;
}
