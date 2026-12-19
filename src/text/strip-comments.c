#include "../../lib/open.h"
#include "../../lib/fmt.h"
#include "../../lib/errmsg.h"
#include "../../lib/str.h"
#include "../../lib/scan.h"
#include "../../lib/getopt.h"
#include "../../lib/charbuf.h"
#include "../../lib/stralloc.h"
#include "../../lib/buffer.h"
#include "../../lib/mmap.h"
#include "../../lib/path.h"
#include "../../lib/unix.h"
#include "../../lib/bool.h"
#include "../../lib/unix.h"
#include <ctype.h>

#if WINDOWS_NATIVE
#include <io.h>
#else
#include <unistd.h>
#endif

static stralloc queue;
static buffer output;
static bool in_place, remove_blank_lines;

size_t consume_output(stralloc* sa, buffer* out);
void
put_str_escaped(buffer* b, const char* str) {
  stralloc esc;
  stralloc_init(&esc);
  stralloc_fmt_pred(&esc, str, str_len(str), (stralloc_fmt_fn*)&fmt_escapecharc, iscntrl);
  buffer_putsa(b, &esc);
}

void
usage(char* av0) {
  buffer_putm_internal(buffer_1,
                       "Usage: ",
                       str_basename(av0),
                       " [OPTIONS] [FILES...]\n"
                       "\n"
                       "Options:\n"
                       "\n"
                       "  -h, --help              Show this help\n"
                       "  -i, --in-place          Write to input file\n"
                       "  -b, --remove-blank      Remove blank lines\n"
                       "\n",
                       NULL);
  buffer_flush(buffer_1);
}

void
put_line(stralloc* sa, const char* x, ssize_t len) {
  if(len > 1) {
    if((x[len - 1] == '\n' || x[len - 1] == '\r'))

      len--;

    while(len >= 1 && isspace(x[len - 1]))
      len--;
  }

  if(len > 0) {
#ifdef DEBUG_OUTPUT_
    buffer_puts(buffer_2, "put_line(");
    buffer_dump(buffer_2, b);
    buffer_puts(buffer_2, ", ");
    buffer_putptr(buffer_2, x);
    buffer_puts(buffer_2, ", ");
    buffer_putlong(buffer_2, len);
    buffer_puts(buffer_2, ");");
    buffer_putnlflush(buffer_2);
#endif
    stralloc_catb(sa, x, len);
  }

  stralloc_catb(sa, "\n", 1);

  if(len > 0)
    consume_output(sa, &output);
}

size_t
eat_line(const char** s, size_t n, buffer* out) {
  const char* x = *s;
  size_t q, p = scan_noncharsetnskip(x, "\n\r", n);

  if(p < n) {
    q = scan_charsetnskip(&x[p], "\n\r", n - p);

    if(p == 0 && q == n)
      return p;

    if(!remove_blank_lines || p > 0)
      buffer_put(out, x, p + (q > 2 ? 2 : q));

    x += p + q;
    n -= p + q;
  }

  *s = x;
  return p;
}

size_t
consume_output(stralloc* sa, buffer* out) {
  size_t prevlen = -1;
  const char *s = sa->s, *e = sa->s + sa->len;

  while(s < e) {
    size_t r = eat_line(&s, e - s, out);

    if(r == 0)
      if(prevlen)
        break;

#ifdef DEBUG_OUTPUT_
    buffer_puts(buffer_2, "eat_line() = ");
    buffer_putlong(buffer_2, r);
    buffer_putnlflush(buffer_2);
#endif
    prevlen = r;
  }

  if(s > sa->s && s < e) {
    stralloc_remove(sa, 0, s - sa->s);
  } else {
    stralloc_zero(sa);
  }

#ifdef DEBUG_OUTPUT_
  buffer_puts(buffer_2, "remaining ");
  buffer_putlong(buffer_2, e - s);
  buffer_putnlflush(buffer_2);
#endif
  return s - sa->s;
}

int
strip_comments(charbuf* in, buffer* out) {
  int c;
  stralloc line;

  stralloc_init(&line);

  enum { STATE_CODE, STATE_SINGLE_QUOTE, STATE_DOUBLE_QUOTE, STATE_TEMPLATE,
         STATE_LINE_COMMENT, STATE_BLOCK_COMMENT, STATE_BLOCK_STAR } state = STATE_CODE;

  while((c = charbuf_get(in)) > 0) {
    switch(state) {
    case STATE_CODE:
      if(c == '\'') {
        state = STATE_SINGLE_QUOTE;
        stralloc_catc(&line, c);
      } else if(c == '"') {
        state = STATE_DOUBLE_QUOTE;
        stralloc_catc(&line, c);
      } else if(c == '`') {
        state = STATE_TEMPLATE;
        stralloc_catc(&line, c);
      } else if(c == '/') {
        int c2 = charbuf_peek(in);
        if(c2 == '/') {
          state = STATE_LINE_COMMENT;
          charbuf_skip(in);
        } else if(c2 == '*') {
          state = STATE_BLOCK_COMMENT;
          charbuf_skip(in);
        } else {
          stralloc_catc(&line, c);
        }
      } else if(c == '\n') {
        put_line(&queue, line.s, line.len);
        stralloc_zero(&line);
      } else {
        stralloc_catc(&line, c);
      }
      break;

    case STATE_SINGLE_QUOTE:
      if(c == '\\') {
        stralloc_catc(&line, c);
      } else if(c == '\'') {
        state = STATE_CODE;
      } else if(c == '\n') {
        put_line(&queue, line.s, line.len);
        stralloc_zero(&line);
        state = STATE_CODE;
      } else {
        stralloc_catc(&line, c);
      }
      break;

    case STATE_DOUBLE_QUOTE:
      if(c == '\\') {
        stralloc_catc(&line, c);
      } else if(c == '"') {
        state = STATE_CODE;
      } else if(c == '\n') {
        put_line(&queue, line.s, line.len);
        stralloc_zero(&line);
        state = STATE_CODE;
      } else {
        stralloc_catc(&line, c);
      }
      break;

    case STATE_TEMPLATE:
      if(c == '\\') {
        stralloc_catc(&line, c);
      } else if(c == '`') {
        state = STATE_CODE;
      } else if(c == '\n') {
        put_line(&queue, line.s, line.len);
        stralloc_zero(&line);
        state = STATE_CODE;
      } else {
        stralloc_catc(&line, c);
      }
      break;

    case STATE_LINE_COMMENT:
      if(c == '\n') {
        put_line(&queue, line.s, line.len);
        stralloc_zero(&line);
        state = STATE_CODE;
      }
      break;

    case STATE_BLOCK_COMMENT:
      if(c == '*') {
        state = STATE_BLOCK_STAR;
      }
      break;

    case STATE_BLOCK_STAR:
      if(c == '/') {
        state = STATE_CODE;
      } else if(c == '*') {
        /* stay in STATE_BLOCK_STAR */
      } else {
        state = STATE_BLOCK_COMMENT;
      }
      break;
    }
  }

  /* At EOF: only flush if line has content */
  if(line.len > 0)
    put_line(&queue, line.s, line.len);

  if(queue.len > 0)
    consume_output(&queue, out);

  buffer_flush(out);
  stralloc_free(&line);
  charbuf_close(in);
  return 0;
}

int
main(int argc, char* argv[]) {
  int c, index = 0, in_fd = STDIN_FILENO, out_fd = STDOUT_FILENO;
  stralloc tmp;
  const char *x, *in_path = 0, *out_path = 0;
  charbuf input;
  char* tmpl = NULL;
  struct unix_longopt opts[] = {
      {"help", 0, NULL, 'h'},
      {"in-place", 0, NULL, 'i'},
      {"remove-blank", 0, NULL, 'b'},
      {0, 0, 0, 0},
  };

  errmsg_iam(argv[0]);

  for(; (c = unix_getopt_long(argc, argv, "hib", opts, &index)) != -1;) {
    if(c == 0)
      continue;

    switch(c) {
      case 'h': usage(argv[0]); return 0;
      case 'i': in_place = true; break;
      case 'b': remove_blank_lines = true; break;

      default: usage(argv[0]); return 1;
    }
  }

  stralloc_init(&tmp);

  if(unix_optind < argc) {
#ifdef DEBUG_OUTPUT
    buffer_putm_internal(buffer_2, "Opening input file '", argv[unix_optind], "'...", NULL);
    buffer_putnlflush(buffer_2);
#endif
    in_fd = open_read((in_path = argv[unix_optind]));
    unix_optind++;
  }

  if(unix_optind < argc) {
#ifdef DEBUG_OUTPUT
    buffer_putm_internal(buffer_2, "Opening output file '", argv[unix_optind], "'...", NULL);
    buffer_putnlflush(buffer_2);
#endif
    out_fd = open_trunc((out_path = argv[unix_optind]));
    unix_optind++;
  }

  charbuf_init(&input, (read_fn*)(void*)&read, in_fd, 2);

again:

  if(in_place) {
    stralloc_zero(&tmp);
    path_dirname_s(in_path, &tmp);
    stralloc_catc(&tmp, '/');

    stralloc_cats(&tmp, "strip-comments.XXXXXX");
    stralloc_nul(&tmp);
    tmpl = tmp.s;

    if(out_fd == STDOUT_FILENO) {
      out_fd = open_temp(&tmpl);
      out_path = tmpl;
    }
  }

  buffer_write_fd(&output, out_fd);
  strip_comments(&input, &output);

  buffer_flush(&output);
  close(output.fd);

  if(tmpl) {
    buffer_puts(buffer_1, "tmpl: ");
    buffer_puts(buffer_1, tmpl);
    buffer_putnlflush(buffer_1);
  }

  #ifdef DEBUG_OUTPUT
  if(out_path) {
    buffer_puts(buffer_1, "out_path: ");
    buffer_puts(buffer_1, out_path);
    buffer_putnlflush(buffer_1);
  }
#else
  (void)out_path;
#endif

  charbuf_close(&input);

  if(in_place) {
    if(unlink(in_path) != 0)
      errmsg_warnsys("unlink: ", in_path, 0);

    if(link(tmpl, in_path) == 0) {
      unlink(tmpl);
    } else {
      errmsg_warnsys("unlink: ", tmpl, 0);
    }

    if(out_path == 0) {
      in_path = argv[unix_optind++];
      in_fd = open_read(in_path);
      goto again;
    }
  }
}
