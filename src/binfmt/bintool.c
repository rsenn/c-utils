/* bintool lists, searches and cuts ELF, PE, COFF, OMF and Mach-O files */
#include "../../lib/unix.h"
#include "../../lib/buffer.h"
#include "../../lib/binfmt.h"
#include "../../lib/byte.h"
#include "../../lib/str.h"
#include "../../lib/scan.h"
#include "../../lib/fmt.h"
#include "../../lib/errmsg.h"

enum {
  SHOW_HEADER = 1 << 0,
  SHOW_SECTIONS = 1 << 1,
  SHOW_SYMBOLS = 1 << 2,
  SHOW_NEEDED = 1 << 3,
  SHOW_IMPORTS = 1 << 4,
  SHOW_EXPORTS = 1 << 5,
  SHOW_FILE = 1 << 6,
  SHOW_OPTIONAL = 1 << 7,
  SHOW_EXPORTDIR = 1 << 8,
  SHOW_DIRECTORIES = 1 << 9,
  SHOW_SEGMENTS = 1 << 10,
  SHOW_DYNAMIC = 1 << 11,
  SHOW_INTERP = 1 << 12,
  SHOW_SONAME = 1 << 13,
  SHOW_VERBOSE = 1 << 14,
  SHOW_RECORDS = 1 << 15,
  SHOW_LINES = 1 << 16,
};

enum { DEFINED = 1, UNDEFINED = 2 };

typedef struct {
  unsigned show;     /* SHOW_* */
  unsigned symbols;  /* DEFINED, UNDEFINED */
  unsigned radix;    /* 10 or 16 */
  int rva;           /* addresses are relative to the image base */
  int range;         /* sections show where they end, not their sizes */
  int info;          /* cut: print where the part is */
  int cut_headers;
  const char *cut_section, *cut_symbol;
  const char *to_addr, *to_offset;
  const char* search;
} options;

static void
usage(const char* av0) {
  buffer_putm_internal(buffer_1,
                       "Usage: ",
                       str_basename(av0),
                       " [OPTIONS] <file...>\n",
                       "\n",
                       "Lists, searches and cuts ELF, PE, COFF, OMF and Mach-O files.\n",
                       "\n",
                       "Listing (default -Hsy):\n",
                       "  -h, --help              Show this help\n",
                       "  -H, --header            The header line: format and bits\n",
                       "  -s, --sections          Sections\n",
                       "  -y, --symbols           Symbols\n",
                       "  -D, --defined           Defined symbols only\n",
                       "  -U, --undefined         Undefined symbols only\n",
                       "  -n, -d, --needed        Needed libraries\n",
                       "  -i, --imports           Imported symbols\n",
                       "  -e, --exports           Exported symbols\n",
                       "  -F, --file-header       Members of the file headers\n",
                       "  -O, --optional-header   Members of the optional header\n",
                       "  -E, --export-directory  Members of the PE export directory\n",
                       "  -T, --data-directory    PE data directories\n",
                       "  -l, --segments          Program headers or segments\n",
                       "  -Y, --dynamic           Entries of the ELF dynamic segment\n",
                       "  -I, --interp            Program interpreter\n",
                       "  -L, --soname            Name of the library\n",
                       "  -V, --section-info      Type, flags and alignment of sections\n",
                       "  -k, --records           All symbols, load commands or OMF records\n",
                       "  -j, --lines             COFF line numbers\n",
                       "\n",
                       "Addresses and searching:\n",
                       "  -o, --offset-rva OFF    The address of a file offset\n",
                       "  -a, --rva-offset ADDR   The file offset of an address\n",
                       "  -S, --search BYTES      Offsets of a text or of 0xHEXBYTES\n",
                       "  -R, --rva               Addresses relative to the image base\n",
                       "  -r, --radix 10|16       Radix of the numbers\n",
                       "  -w, --range             Section ends instead of sizes\n",
                       "\n",
                       "Writing raw bytes of one part:\n",
                       "  -P, --cut-headers       The headers before the first section\n",
                       "  -C, --cut-section NAME|#N\n",
                       "  -f, --cut-function SYMBOL\n",
                       "  -N, --no-data           Print: offset size address bits\n",
                       "\n",
                       "Example: ",
                       str_basename(av0),
                       " -f main a.out | ndisasm -b 64 -\n",
                       (char*)0);
  buffer_flush(buffer_1);
}

/* a number in the chosen radix, hex has 16 digits */
static void
put_num(const options* o, uint64 v) {
  if(o->radix == 10)
    buffer_putulonglong(buffer_1, v);
  else
    buffer_putxlonglong0(buffer_1, v, 16);
}

static void
put_strview(strview s) {
  buffer_put(buffer_1, s.str, s.len);
}

static const char*
type_name(binfmt_type t) {
  switch(t) {
    case ELF: return "ELF";
    case PE: return "PE";
    case MACH_O: return "MACHO";
    case COFF: return "COFF";
    case OMF: return "OMF";
  }

  return "?";
}

/* the letter nm(1) would print */
static int
symbol_letter(const binfmt_symbol* sym) {
  int c;

  if(sym->flags & BINFMT_UNDEF)
    return 'U';

  if(sym->flags & BINFMT_WEAK)
    return 'W';

  if(sym->secflags & BINFMT_X)
    c = 'T';
  else if(sym->secflags & BINFMT_BSS)
    c = 'B';
  else if(sym->secflags & BINFMT_W)
    c = 'D';
  else if(sym->secflags & BINFMT_R)
    c = 'R';
  else
    c = '?';

  if(!(sym->flags & BINFMT_GLOBAL) && c != '?')
    c += 'a' - 'A';

  return c;
}

static void
list_sections(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_section sec;

  while(binfmt_next_section(bf, &cursor, &sec) == 1) {
    buffer_puts(buffer_1, "S ");
    put_num(o, o->rva ? sec.addr - bf->base : sec.addr);
    buffer_putspace(buffer_1);
    put_num(o, o->range ? (o->rva ? sec.addr - bf->base : sec.addr) + sec.size : sec.size);
    buffer_putspace(buffer_1);
    put_num(o, sec.offset);
    buffer_putspace(buffer_1);
    put_num(o, o->range ? sec.offset + sec.filesize : sec.filesize);
    buffer_putspace(buffer_1);
    buffer_putc(buffer_1, (sec.flags & BINFMT_R) ? 'r' : '-');
    buffer_putc(buffer_1, (sec.flags & BINFMT_W) ? 'w' : '-');
    buffer_putc(buffer_1, (sec.flags & BINFMT_X) ? 'x' : '-');
    buffer_putc(buffer_1, (sec.flags & BINFMT_BSS) ? 'b' : '-');
    buffer_putspace(buffer_1);
    put_strview(sec.name);
    buffer_putnlflush(buffer_1);
  }
}

static void
list_symbols(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_symbol sym;

  while(binfmt_next_symbol(bf, &cursor, &sym) == 1) {
    if(!(o->symbols & ((sym.flags & BINFMT_UNDEF) ? UNDEFINED : DEFINED)))
      continue;

    buffer_puts(buffer_1, "Y ");
    put_num(o, sym.value);
    buffer_putspace(buffer_1);
    buffer_putc(buffer_1, symbol_letter(&sym));
    buffer_putspace(buffer_1);
    put_strview(sym.name);
    buffer_putnlflush(buffer_1);
  }
}

/* the header members of the chosen groups */
static void
list_fields(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_field f;

  while(binfmt_next_field(bf, &cursor, &f) == 1) {
    unsigned show = f.group[0] == 'o' ? SHOW_OPTIONAL : f.group[0] == 'e' ? SHOW_EXPORTDIR : SHOW_FILE;

    if(!(o->show & show))
      continue;

    buffer_puts(buffer_1, "F ");
    buffer_puts(buffer_1, f.group);
    buffer_putspace(buffer_1);
    buffer_puts(buffer_1, f.name);
    buffer_putspace(buffer_1);
    put_num(o, f.value);

    if(f.str.len) {
      buffer_putspace(buffer_1);
      put_strview(f.str);
    }

    buffer_putnlflush(buffer_1);
  }
}

static void
list_directories(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_section dir;

  while(binfmt_next_directory(bf, &cursor, &dir) == 1) {
    buffer_puts(buffer_1, "T ");
    put_num(o, o->rva && dir.addr ? dir.addr - bf->base : dir.addr);
    buffer_putspace(buffer_1);
    put_num(o, dir.size);
    buffer_putspace(buffer_1);
    put_num(o, dir.offset);
    buffer_putspace(buffer_1);
    if(dir.name.len)
      put_strview(dir.name);
    else
      buffer_puts(buffer_1, "-");

    buffer_putnlflush(buffer_1);
  }
}

static void
list_segments(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_segment g;

  while(binfmt_next_segment(bf, &cursor, &g) == 1) {
    uint64 numbers[] = {o->rva && g.addr ? g.addr - bf->base : g.addr, g.memsize, g.offset, g.filesize, g.paddr};
    unsigned i;

    buffer_puts(buffer_1, "P");

    for(i = 0; i < sizeof(numbers) / sizeof(*numbers); i++) {
      buffer_putspace(buffer_1);
      put_num(o, numbers[i]);
    }

    buffer_putspace(buffer_1);
    buffer_puts(buffer_1, g.flags & BINFMT_R ? "r" : "-");
    buffer_puts(buffer_1, g.flags & BINFMT_W ? "w" : "-");
    buffer_puts(buffer_1, g.flags & BINFMT_X ? "x" : "-");
    buffer_putspace(buffer_1);

    if(g.name.len)
      put_strview(g.name);
    else
      buffer_puts(buffer_1, "-");

    buffer_putnlflush(buffer_1);
  }
}

static void
list_dynamic(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_dynamic d;

  while(binfmt_next_dynamic(bf, &cursor, &d) == 1) {
    buffer_puts(buffer_1, "Y ");
    put_num(o, d.tag);
    buffer_putspace(buffer_1);
    buffer_puts(buffer_1, *d.name ? d.name : "-");
    buffer_putspace(buffer_1);

    if(d.str.len)
      put_strview(d.str);
    else
      put_num(o, d.value);

    buffer_putnlflush(buffer_1);
  }
}

static void
list_name(const char* prefix, strview name) {
  buffer_puts(buffer_1, prefix);
  put_strview(name);
  buffer_putnlflush(buffer_1);
}

/* type, alignment and the named flags of each section */
static void
list_section_info(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_section sec;

  while(binfmt_next_section(bf, &cursor, &sec) == 1) {
    const char* type = binfmt_section_typename(bf, sec.type);
    unsigned bit;

    buffer_puts(buffer_1, "V ");
    put_strview(sec.name);
    buffer_putspace(buffer_1);

    if(*type)
      buffer_puts(buffer_1, type);
    else
      put_num(o, sec.type);

    buffer_putspace(buffer_1);
    put_num(o, sec.align);
    buffer_putspace(buffer_1);
    put_num(o, sec.rawflags);

    for(bit = 0; bit < 64 && sec.rawflags >> bit; bit++) {
      const char* flag;

      if((sec.rawflags >> bit & 1) && (flag = binfmt_section_flagname(bf, bit))) {
        buffer_putspace(buffer_1);
        buffer_puts(buffer_1, flag);
      }
    }

    buffer_putnlflush(buffer_1);
  }
}

static void
put_word(const char* s) {
  buffer_putspace(buffer_1);
  buffer_puts(buffer_1, *s ? s : "-");
}

/* every entry of the main table, each followed by its details */
static void
list_records(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_record r;

  while(binfmt_next_record(bf, &cursor, &r) == 1) {
    uint64 numbers[] = {r.number, r.offset, r.type, r.value, r.size, r.section};
    size_t acur = 0;
    binfmt_field f;
    unsigned i;

    buffer_puts(buffer_1, "K");

    for(i = 0; i < sizeof(numbers) / sizeof(*numbers); i++) {
      buffer_putspace(buffer_1);
      put_num(o, numbers[i]);
    }

    put_word(r.kind);
    put_word(r.bind);

    if(r.name.len) {
      buffer_putspace(buffer_1);
      put_strview(r.name);
    }

    buffer_putnlflush(buffer_1);

    while(binfmt_next_aux(bf, &r, &acur, &f) == 1) {
      buffer_puts(buffer_1, "A ");
      buffer_puts(buffer_1, f.name);
      buffer_putspace(buffer_1);
      put_num(o, f.value);

      if(f.str.len) {
        buffer_putspace(buffer_1);
        put_strview(f.str);
      }

      buffer_putnlflush(buffer_1);
    }
  }
}

static void
list_lines(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_line l;

  while(binfmt_next_line(bf, &cursor, &l) == 1) {
    buffer_puts(buffer_1, "J ");
    buffer_putulonglong(buffer_1, l.section);
    buffer_putspace(buffer_1);
    buffer_putulonglong(buffer_1, l.line);
    buffer_putspace(buffer_1);
    put_num(o, l.addr);
    buffer_putspace(buffer_1);
    put_num(o, l.offset);

    if(l.name.len) {
      buffer_putspace(buffer_1);
      put_strview(l.name);
    }

    buffer_putnlflush(buffer_1);
  }
}

static void
list_needed(const binfmt_file* bf) {
  size_t cursor = 0, len;
  const char* lib;

  while(binfmt_next_needed(bf, &cursor, &lib, &len) == 1) {
    buffer_puts(buffer_1, "D ");
    buffer_put(buffer_1, lib, len);
    buffer_putnlflush(buffer_1);
  }
}

static void
list_imports(const binfmt_file* bf) {
  size_t cursor = 0;
  binfmt_import imp;

  while(binfmt_next_import(bf, &cursor, &imp) == 1) {
    buffer_puts(buffer_1, "I ");

    if(imp.lib.len)
      put_strview(imp.lib);
    else
      buffer_putc(buffer_1, '-');

    buffer_putspace(buffer_1);

    if(imp.name.len) {
      put_strview(imp.name);
    } else {
      buffer_putc(buffer_1, '#');
      buffer_putulonglong(buffer_1, imp.ordinal);
    }

    if(bf->type == PE && imp.name.len) {
      buffer_putspace(buffer_1);
      buffer_putulonglong(buffer_1, imp.hint);
    }

    buffer_putnlflush(buffer_1);
  }
}

static void
list_exports(const binfmt_file* bf, const options* o) {
  size_t cursor = 0;
  binfmt_symbol sym;

  while(binfmt_next_export(bf, &cursor, &sym) == 1) {
    buffer_puts(buffer_1, "E ");
    put_num(o, o->rva && sym.value >= bf->base ? sym.value - bf->base : sym.value);
    buffer_putspace(buffer_1);
    put_strview(sym.name);

    if(sym.ordinal) {
      buffer_puts(buffer_1, " @");
      buffer_putulonglong(buffer_1, sym.ordinal);
    }

    buffer_putnlflush(buffer_1);
  }
}

static void
list_file(const binfmt_file* bf, const options* o) {
  if(o->show & SHOW_HEADER) {
    buffer_puts(buffer_1, "H ");
    buffer_puts(buffer_1, type_name(bf->type));
    buffer_puts(buffer_1, bf->bits == B64 ? " 64\n" : " 32\n");
  }

  if(o->show & (SHOW_FILE | SHOW_OPTIONAL | SHOW_EXPORTDIR))
    list_fields(bf, o);

  if(o->show & SHOW_DIRECTORIES)
    list_directories(bf, o);

  if(o->show & SHOW_INTERP) {
    strview name;

    if(binfmt_interp(bf, &name) == 1)
      list_name("I ", name);
  }

  if(o->show & SHOW_SONAME) {
    strview name;

    if(binfmt_soname(bf, &name) == 1)
      list_name("L ", name);
  }

  if(o->show & SHOW_SEGMENTS)
    list_segments(bf, o);

  if(o->show & SHOW_DYNAMIC)
    list_dynamic(bf, o);

  if(o->show & SHOW_VERBOSE)
    list_section_info(bf, o);

  if(o->show & SHOW_RECORDS)
    list_records(bf, o);

  if(o->show & SHOW_LINES)
    list_lines(bf, o);

  if(o->show & SHOW_SECTIONS)
    list_sections(bf, o);

  if(o->show & SHOW_SYMBOLS)
    list_symbols(bf, o);

  if(o->show & SHOW_NEEDED)
    list_needed(bf);

  if(o->show & SHOW_IMPORTS)
    list_imports(bf);

  if(o->show & SHOW_EXPORTS)
    list_exports(bf, o);
}

/* decimal or 0x hex, the whole argument */
static int
parse_number(const char* s, uint64* v) {
  unsigned long long n;
  size_t len;

  if(str_start(s, "0x"))
    s += 2, len = scan_xlonglong(s, &n);
  else
    len = scan_ulonglong(s, &n);

  *v = n;
  return len && !s[len];
}

/* -o and -a */
static int
convert(const binfmt_file* bf, const options* o, const char* filename) {
  uint64 v, result;
  const char* arg = o->to_addr ? o->to_addr : o->to_offset;

  if(!parse_number(arg, &v)) {
    errmsg_warn("not a number: ", arg, (char*)0);
    return 1;
  }

  if(o->to_addr ? !binfmt_offset2addr(bf, v, &result)
                : !binfmt_addr2offset(bf, o->rva ? v + bf->base : v, &result)) {
    errmsg_warn(filename, ": not loaded: ", arg, (char*)0);
    return 1;
  }

  if(o->to_addr && o->rva)
    result -= bf->base;

  buffer_puts(buffer_1, o->radix == 10 ? "" : "0x");
  put_num(o, result);
  buffer_putnlflush(buffer_1);
  return 0;
}

static int
hex_digit(int c) {
  if(c >= '0' && c <= '9')
    return c - '0';

  c |= 0x20;
  return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* the bytes to search for: 0x... is hex in the order written, else text
   returns the length, 0 when the argument is bad */
static size_t
parse_pattern(const char* s, char* out, size_t max) {
  size_t n = 0;

  if(!str_start(s, "0x")) {
    if((n = str_len(s)) > max)
      return 0;

    byte_copy(out, n, s);
    return n;
  }

  for(s += 2; *s; s += 2) {
    int hi = hex_digit(s[0]), lo = hi < 0 ? -1 : hex_digit(s[1]);

    if(lo < 0 || n >= max)
      return 0;

    out[n++] = hi << 4 | lo;
  }

  return n;
}

/* every place of the pattern in the bytes of the sections */
static int
search(const binfmt_file* bf, const options* o, const char* filename) {
  char pattern[256];
  size_t len, cursor = 0, found = 0;
  binfmt_section sec;

  if(!(len = parse_pattern(o->search, pattern, sizeof(pattern)))) {
    errmsg_warn("bad search pattern: ", o->search, (char*)0);
    return 1;
  }

  while(binfmt_next_section(bf, &cursor, &sec) == 1) {
    const char* x;
    size_t n, i = 0;

    if(sec.offset > bf->filesize || sec.filesize > bf->filesize - sec.offset)
      continue;

    x = (const char*)bf->baseaddr + sec.offset;
    n = sec.filesize;

    while(n - i >= len) {
      uint64 at;

      i += byte_findb(x + i, n - i, pattern, len);

      if(i >= n)
        break;

      at = o->rva ? sec.addr + i - bf->base : sec.offset + i;
      buffer_puts(buffer_1, o->radix == 10 ? "" : "0x");
      put_num(o, at);
      buffer_putspace(buffer_1);
      put_strview(sec.name);
      buffer_putnlflush(buffer_1);
      found++;
      i++;
    }
  }

  if(!found)
    errmsg_warn(filename, ": not found: ", o->search, (char*)0);

  return !found;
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

/* -P, -C and -f */
static int
cut(const binfmt_file* bf, const options* o, const char* filename) {
  uint64 offset = 0, size = 0, addr = 0;
  binfmt_section sec;
  binfmt_symbol sym;

  if(o->cut_headers) {
    if(!(size = header_size(bf))) {
      errmsg_warn(filename, ": no section data to end the headers", (char*)0);
      return 1;
    }

  } else if(o->cut_section) {
    if(!find_section(bf, o->cut_section, &sec)) {
      errmsg_warn(filename, ": no section ", o->cut_section, (char*)0);
      return 1;
    }

    if(!sec.filesize && sec.size) {
      errmsg_warn(filename, ": no bytes in the file for section ", o->cut_section, (char*)0);
      return 1;
    }

    offset = sec.offset;
    size = sec.filesize;
    addr = sec.addr;

  } else {
    uint64 start, end;

    if(!find_symbol(bf, o->cut_symbol, &sym, &sec) || sym.value < sec.addr) {
      errmsg_warn(filename, ": no defined symbol ", o->cut_symbol, (char*)0);
      return 1;
    }

    start = sym.value - sec.addr;
    end = symbol_end(bf, &sym, &sec) - sec.addr;

    if(start > sec.filesize || end < start || end > sec.filesize) {
      errmsg_warn(filename, ": no bytes in the file for ", o->cut_symbol, (char*)0);
      return 1;
    }

    offset = sec.offset + start;
    size = end - start;
    addr = sym.value;
  }

  /* subtract, the sum can wrap around */
  if(offset > bf->filesize || size > bf->filesize - offset) {
    errmsg_warn(filename, ": the part lies outside the file", (char*)0);
    return 1;
  }

  if(o->info) {
    buffer_puts(buffer_1, "0x");
    buffer_putxlonglong0(buffer_1, offset, 16);
    buffer_puts(buffer_1, " 0x");
    buffer_putxlonglong0(buffer_1, size, 16);
    buffer_puts(buffer_1, " 0x");
    buffer_putxlonglong0(buffer_1, addr, 16);
    buffer_puts(buffer_1, bf->bits == B64 ? " 64\n" : " 32\n");
  } else {
    buffer_put(buffer_1, (const char*)bf->baseaddr + offset, size);
  }

  if(buffer_flush(buffer_1)) {
    errmsg_warnsys("write", (char*)0);
    return 1;
  }

  return 0;
}

static int
process(const char* filename, const options* o) {
  binfmt_file bf;
  int status = 0;

  if(binfmt_open(&bf, filename)) {
    errmsg_warnsys(filename, (char*)0);
    return 1;
  }

  if(o->cut_headers || o->cut_section || o->cut_symbol)
    status = cut(&bf, o, filename);
  else if(o->to_addr || o->to_offset)
    status = convert(&bf, o, filename);
  else if(o->search)
    status = search(&bf, o, filename);
  else
    list_file(&bf, o);

  binfmt_close(&bf);
  return status;
}

int
main(int argc, char** argv) {
  int c, index = 0, status = 0, cuts, modes;
  options o;
  struct unix_longopt opts[] = {{"help", 0, NULL, 'h'},
                                {"header", 0, NULL, 'H'},
                                {"sections", 0, NULL, 's'},
                                {"symbols", 0, NULL, 'y'},
                                {"defined", 0, NULL, 'D'},
                                {"undefined", 0, NULL, 'U'},
                                {"needed", 0, NULL, 'n'},
                                {"deps", 0, NULL, 'd'},
                                {"imports", 0, NULL, 'i'},
                                {"exports", 0, NULL, 'e'},
                                {"file-header", 0, NULL, 'F'},
                                {"optional-header", 0, NULL, 'O'},
                                {"export-directory", 0, NULL, 'E'},
                                {"data-directory", 0, NULL, 'T'},
                                {"segments", 0, NULL, 'l'},
                                {"dynamic", 0, NULL, 'Y'},
                                {"interp", 0, NULL, 'I'},
                                {"soname", 0, NULL, 'L'},
                                {"section-info", 0, NULL, 'V'},
                                {"records", 0, NULL, 'k'},
                                {"lines", 0, NULL, 'j'},
                                {"offset-rva", 1, NULL, 'o'},
                                {"rva-offset", 1, NULL, 'a'},
                                {"search", 1, NULL, 'S'},
                                {"rva", 0, NULL, 'R'},
                                {"radix", 1, NULL, 'r'},
                                {"range", 0, NULL, 'w'},
                                {"cut-headers", 0, NULL, 'P'},
                                {"cut-section", 1, NULL, 'C'},
                                {"cut-function", 1, NULL, 'f'},
                                {"no-data", 0, NULL, 'N'},
                                {0, 0, 0, 0}};

  errmsg_iam(argv[0]);
  byte_zero(&o, sizeof(o));
  o.radix = 16;

  while((c = unix_getopt_long(argc, argv, "hHsyDUndieFOETlYILVkjwo:a:S:Rr:PC:f:N", opts, &index)) != -1) {
    switch(c) {
      case '\0': break;
      case 'h': usage(argv[0]); return 0;
      case 'H': o.show |= SHOW_HEADER; break;
      case 's': o.show |= SHOW_SECTIONS; break;
      case 'y': o.show |= SHOW_SYMBOLS; break;
      case 'D': o.symbols |= DEFINED, o.show |= SHOW_SYMBOLS; break;
      case 'U': o.symbols |= UNDEFINED, o.show |= SHOW_SYMBOLS; break;
      case 'n':
      case 'd': o.show |= SHOW_NEEDED; break;
      case 'i': o.show |= SHOW_IMPORTS; break;
      case 'e': o.show |= SHOW_EXPORTS; break;
      case 'F': o.show |= SHOW_FILE | SHOW_OPTIONAL; break;
      case 'O': o.show |= SHOW_OPTIONAL; break;
      case 'E': o.show |= SHOW_EXPORTDIR; break;
      case 'T': o.show |= SHOW_DIRECTORIES; break;
      case 'l': o.show |= SHOW_SEGMENTS; break;
      case 'Y': o.show |= SHOW_DYNAMIC; break;
      case 'I': o.show |= SHOW_INTERP; break;
      case 'L': o.show |= SHOW_SONAME; break;
      case 'V': o.show |= SHOW_VERBOSE; break;
      case 'k': o.show |= SHOW_RECORDS; break;
      case 'j': o.show |= SHOW_LINES; break;
      case 'o': o.to_addr = unix_optarg; break;
      case 'a': o.to_offset = unix_optarg; break;
      case 'S': o.search = unix_optarg; break;
      case 'R': o.rva = 1; break;
      case 'r': o.radix = str_equal(unix_optarg, "10") ? 10 : 16; break;
      case 'w': o.range = 1; break;
      case 'P': o.cut_headers = 1; break;
      case 'C': o.cut_section = unix_optarg; break;
      case 'f': o.cut_symbol = unix_optarg; break;
      case 'N': o.info = 1; break;
      default: usage(argv[0]); return 1;
    }
  }

  cuts = o.cut_headers + !!o.cut_section + !!o.cut_symbol;
  modes = !!cuts + !!o.to_addr + !!o.to_offset + !!o.search + !!o.show;

  /* one job per call, raw bytes come from one file */
  if(modes > 1 || cuts > 1 || argc == unix_optind || (cuts && argc - unix_optind != 1)) {
    usage(argv[0]);
    return 1;
  }

  if(!o.show)
    o.show = SHOW_HEADER | SHOW_SECTIONS | SHOW_SYMBOLS;

  if(!o.symbols)
    o.symbols = DEFINED | UNDEFINED;

  for(; argv[unix_optind]; ++unix_optind)
    if(process(argv[unix_optind], &o))
      status = 1;

  buffer_flush(buffer_1);
  return status;
}
