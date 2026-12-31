/* -*- Mode: C; indent-tabs-mode: nil;
 * c-basic-offset: 4 -*- */

#include "../../lib/unix.h"
#include "../../lib/buffer.h"
#include "../../lib/binfmt.h"
#include "../../lib/str.h"
#include "../../lib/errmsg.h"

static int show_header, show_sections;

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
  }

  return "?";
}

static int
list_file(const char* filename) {
  binfmt_file bf;
  size_t cursor = 0;
  binfmt_section sec;

  if(binfmt_open(&bf, filename)) {
    errmsg_warnsys(filename, ": ", 0);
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
      buffer_put(buffer_1, sec.name, sec.namelen);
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
                                {0, 0, 0, 0}};

  errmsg_iam(argv[0]);

  for(;;) {
    c = unix_getopt_long(argc, argv, "hs", opts, &index);

    if(c == -1)
      break;

    if(c == '\0')
      continue;

    switch(c) {
      case 'h': show_header = 1; break;
      case 's': show_sections = 1; break;
      default: usage(argv[0]); return 1;
    }
  }

  if(!(show_header | show_sections))
    show_header = show_sections = 1;

  for(; argv[unix_optind]; ++unix_optind) {
    if(list_file(argv[unix_optind]))
      status = 1;
  }

  buffer_flush(buffer_1);
  return status;
}
