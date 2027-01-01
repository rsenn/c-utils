/* -*- Mode: C; indent-tabs-mode: nil;
 * c-basic-offset: 4 -*- */

#include "../../lib/unix.h"
#include "../../lib/buffer.h"
#include "../../lib/binfmt.h"
#include "../../lib/str.h"
#include "../../lib/errmsg.h"

static int show_header, show_sections, show_symbols, show_needed, show_imports, show_exports;

void
usage(char* av0) {
  buffer_putm_internal(buffer_1,
                       "Usage: ",
                       str_basename(av0),
                       " [OPTIONS] <file...>\n",
                       "\n",
                       "Options:\n",
                       "\n",
                       "  -h, --header          Show the header line\n",
                       "  -s, --sections        Show the sections\n",
                       "  -y, --symbols         Show the symbols\n",
                       "  -d, --needed          Show needed libraries\n",
                       "  -i, --imports         Show imported symbols\n",
                       "  -e, --exports         Show exported symbols\n",
                       "\n",
                       NULL);
  buffer_flush(buffer_1);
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

static int
list_file(const char* filename) {
  binfmt_file bf;
  size_t cursor = 0, symcursor = 0;
  binfmt_section sec;
  binfmt_symbol sym;

  if(binfmt_open(&bf, filename)) {
    errmsg_warnsys(filename, 0);
    return 1;
  }

  if(show_header) {
    buffer_puts(buffer_1, "H ");
    buffer_puts(buffer_1, type_name(bf.type));
    buffer_puts(buffer_1, bf.bits == B64 ? " 64\n" : " 32\n");
  }

  if(show_sections) {
    while(binfmt_next_section(&bf, &cursor, &sec) == 1) {
      buffer_puts(buffer_1, "S ");
      buffer_putxlonglong0(buffer_1, sec.addr, 16);
      buffer_putspace(buffer_1);
      buffer_putxlonglong0(buffer_1, sec.size, 16);
      buffer_putspace(buffer_1);
      buffer_putxlonglong0(buffer_1, sec.offset, 16);
      buffer_putspace(buffer_1);
      buffer_putc(buffer_1, (sec.flags & BINFMT_R) ? 'r' : '-');
      buffer_putc(buffer_1, (sec.flags & BINFMT_W) ? 'w' : '-');
      buffer_putc(buffer_1, (sec.flags & BINFMT_X) ? 'x' : '-');
      buffer_putc(buffer_1, (sec.flags & BINFMT_BSS) ? 'b' : '-');
      buffer_putspace(buffer_1);
      buffer_put(buffer_1, sec.name.str, sec.name.len);
      buffer_putnlflush(buffer_1);
    }
  }

  if(show_symbols) {
    while(binfmt_next_symbol(&bf, &symcursor, &sym) == 1) {
      buffer_puts(buffer_1, "Y ");
      buffer_putxlonglong0(buffer_1, sym.value, 16);
      buffer_putspace(buffer_1);
      buffer_putc(buffer_1, symbol_letter(&sym));
      buffer_putspace(buffer_1);
      buffer_put(buffer_1, sym.name.str, sym.name.len);
      buffer_putnlflush(buffer_1);
    }
  }

  if(show_needed) {
    size_t needcursor = 0;
    const char* lib;
    size_t len;
    while(binfmt_next_needed(&bf, &needcursor, &lib, &len) == 1) {
      buffer_puts(buffer_1, "D ");
      buffer_put(buffer_1, lib, len);
      buffer_putnlflush(buffer_1);
    }
  }

  if(show_imports) {
    size_t impcursor = 0;
    binfmt_import imp;
    while(binfmt_next_import(&bf, &impcursor, &imp) == 1) {
      buffer_puts(buffer_1, "I ");
      if(imp.lib.len)
        buffer_put(buffer_1, imp.lib.str, imp.lib.len);
      else
        buffer_putc(buffer_1, '-');
      buffer_putspace(buffer_1);
      if(imp.name.len)
        buffer_put(buffer_1, imp.name.str, imp.name.len);
      else {
        buffer_putc(buffer_1, '#');
        buffer_putulonglong(buffer_1, imp.ordinal);
      }
      buffer_putnlflush(buffer_1);
    }
  }

  if(show_exports) {
    size_t expcursor = 0;

    while(binfmt_next_export(&bf, &expcursor, &sym) == 1) {
      buffer_puts(buffer_1, "E ");
      buffer_putxlonglong0(buffer_1, sym.value, 16);
      buffer_putspace(buffer_1);
      buffer_put(buffer_1, sym.name.str, sym.name.len);
      buffer_putnlflush(buffer_1);
    }
  }

  binfmt_close(&bf);
  return 0;
}

int
main(int argc, char** argv) {
  int c, index = 0, status = 0;
  struct unix_longopt opts[] = {{"header", 0, NULL, 'h'},
                                {"sections", 0, NULL, 's'},
                                {"symbols", 0, NULL, 'y'},
                                {"needed", 0, NULL, 'd'},
                                {"imports", 0, NULL, 'i'},
                                {"exports", 0, NULL, 'e'},
                                {0, 0, 0, 0}};

  errmsg_iam(argv[0]);

  for(;;) {
    c = unix_getopt_long(argc, argv, "hsydie", opts, &index);

    if(c == -1)
      break;

    if(c == '\0')
      continue;

    switch(c) {
      case 'h': show_header = 1; break;
      case 's': show_sections = 1; break;
      case 'y': show_symbols = 1; break;
      case 'd': show_needed = 1; break;
      case 'i': show_imports = 1; break;
      case 'e': show_exports = 1; break;
      default: usage(argv[0]); return 1;
    }
  }

  if(!(show_header | show_sections | show_symbols | show_needed | show_imports | show_exports))
    show_header = show_sections = show_symbols = 1;

  for(; argv[unix_optind]; ++unix_optind) {
    if(list_file(argv[unix_optind]))
      status = 1;
  }

  buffer_flush(buffer_1);
  return status;
}
