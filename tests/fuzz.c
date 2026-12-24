/* feeds random input to the parsers, each input in a heap buffer of exactly
 * its size, so AddressSanitizer sees a read past its end.
 *
 *   fuzz [-v] [name [iterations [seed]]]
 *
 * The same seed gives the same inputs; -v writes every input to stderr in hex
 * before it is parsed, the last one is the one which crashed. */
#include "lib/alloc.h"
#include "lib/buffer.h"
#include "lib/byte.h"
#include "lib/coff.h"
#include "lib/elf.h"
#include "lib/http.h"
#include "lib/ini.h"
#include "lib/json.h"
#include "lib/pe.h"
#include "lib/scan.h"
#include "lib/sse.h"
#include "lib/str.h"
#include "lib/textcode.h"
#include "lib/uri.h"
#include "lib/xml.h"

#define MAXLEN 256

static unsigned long state;

static unsigned
rnd(unsigned n) {
  state ^= state << 13;
  state ^= state >> 7;
  state ^= state << 17;
  return (unsigned)(state % n);
}

/* a decoder must neither consume nor put out more than it was given; it takes
 * a string, so the NUL of x[n] is part of the buffer */
#define DECODER(f) \
  static int fuzz_##f(char* x, size_t n) { \
    char* out = alloc(n + 1); \
    size_t len = 0, r; \
\
    n = str_len(x); \
    r = f(x, out, &len); \
    alloc_free(out); \
    return r > n || len > n; \
  }

DECODER(scan_base64)
DECODER(scan_base64url)
DECODER(scan_cescape)
DECODER(scan_hexdump)
DECODER(scan_html)
DECODER(scan_html_tagarg)
DECODER(scan_jsonescape)
DECODER(scan_ldapescape)
DECODER(scan_quotedprintable)
DECODER(scan_urlencoded)
DECODER(scan_uuencoded)
DECODER(scan_yenc)

static int
fuzz_json(char* x, size_t n) {
  jsonval* v;

  json_valid(x, n);

  if((v = json_parse_text(x, n)))
    json_free(v);
  return 0;
}

static void
ignore_value(jsonval* v, void* user) {
  (void)v;
  (void)user;
}

static int
fuzz_ndjson(char* x, size_t n) {
  ndjson nd;
  size_t half = rnd(n + 1);

  ndjson_init(&nd);
  ndjson_feed(&nd, x, half, ignore_value, 0);
  ndjson_feed(&nd, x + half, n - half, ignore_value, 0);
  ndjson_free(&nd);
  return 0;
}

static void
ignore_event(const sse_event* ev, void* user) {
  (void)ev;
  (void)user;
}

static int
fuzz_sse(char* x, size_t n) {
  sse s;
  size_t half = rnd(n + 1);

  sse_init(&s);
  sse_feed(&s, x, half, ignore_event, 0);
  sse_feed(&s, x + half, n - half, ignore_event, 0);
  sse_free(&s);
  return 0;
}

static int
fuzz_xml(char* x, size_t n) {
  buffer b;
  xmlnode* doc;

  buffer_frombuf(&b, x, n);

  if((doc = xml_read_tree(&b)))
    xml_free(doc);
  return 0;
}

static int
fuzz_uri(char* x, size_t n) {
  uri_t u;

  uri_init(&u);
  uri_scan(&u, x, n);
  uri_free(&u);
  return 0;
}

static int
fuzz_ini(char* x, size_t n) {
  buffer b;
  ini_section_t* ini = 0;

  buffer_frombuf(&b, x, n);
  ini_read(&b, &ini);
  return 0;
}

static int
fuzz_http_header(char* x, size_t n) {
  buffer b;
  stralloc line = {0};
  http_response r;

  byte_zero(&r, sizeof(r));
  r.status = HTTP_RECV_HEADER;
  buffer_frombuf(&b, x, n);
  http_read_header(&b, &line, &r);
  stralloc_free(&line);
  stralloc_free(&r.data);
  stralloc_free(&r.boundary);
  return 0;
}

static int
fuzz_elf(char* x, size_t n) {
  elf_check(x, n);
  return 0;
}

static int
fuzz_pe(char* x, size_t n) {
  pe_check(x, n);
  return 0;
}

static int
fuzz_coff(char* x, size_t n) {
  coff_check(x, n);
  return 0;
}

#define WORDS(...) (const char* const[]){__VA_ARGS__, 0}
#define T(name, words) {#name, fuzz_##name, words}

static const struct target {
  const char* name;
  int (*run)(char*, size_t);
  const char* const* words; /* pieces the input is built of, with random bytes */
} targets[] = {
    T(scan_base64, WORDS("QUJD", "=", "==", "\n")),
    T(scan_base64url, WORDS("QUJD", "-_", "=")),
    T(scan_cescape, WORDS("\\x", "\\u", "\\U", "\\0", "\\")),
    T(scan_hexdump, WORDS("0a", "ff ", ":", "|")),
    T(scan_html, WORDS("&amp;", "&#x", "&#", "&not", "<br>", "<p>", "&")),
    T(scan_html_tagarg, WORDS("&amp;", "&#x", "\"", "'", "&")),
    T(scan_jsonescape, WORDS("\\u", "\\ud800", "\\udc00", "\\n", "\\", "\"")),
    T(scan_ldapescape, WORDS("\\", "\\2a", "*")),
    T(scan_quotedprintable, WORDS("=\r\n", "=3D", "=")),
    T(scan_urlencoded, WORDS("%", "%41", "+")),
    T(scan_uuencoded, WORDS("begin 644 a\n", "end\n", "`\n", "M")),
    T(scan_yenc, WORDS("=ybegin ", "=yend ", "line=128 ", "size=9\n", "=")),
    T(json, WORDS("{", "}", "[", "]", ":", ",", "\"", "true", "null", "-1.5e3", "\\u", " ")),
    T(ndjson, WORDS("{}", "[1]", "\n", "\"a\"", "\r\n", "{")),
    T(sse, WORDS("data:", "event:", "id:", "retry:", "\n", "\r\n", "\r", ":")),
    T(xml, WORDS("<a>", "</a>", "<", ">", "/>", " x=\"", "\"", "<!--", "-->", "<![CDATA[", "]]>", "<?xml", "?>", "&lt;")),
    T(uri, WORDS("http://", "a@", ":80", "[::1]", "/", "?", "#", "%2")),
    T(ini, WORDS("[", "]", "=", "\n", ";", "key", "\"")),
    T(http_header, WORDS("HTTP/1.1 200 OK\r\n", "Content-Length: ", "Transfer-Encoding: chunked\r\n", "Content-Type: multipart/x; boundary=", "\r\n", ": ", "99999999999999999999")),
    T(elf, WORDS("\177ELF\1\1\1", "\177ELF\2\1\1", "\x40", "\xff\xff", "\x34")),
    T(pe, WORDS("MZ", "PE\0\0", "\x40", "\x0b\x01", "\x0b\x02", "\xe0")),
    T(coff, WORDS("\x4c\x01", "\x64\x86", "\x12\x34", "\x14", "\x28", ".text")),
};

/* a word, or a byte of any value; binary formats get many zero bytes */
static size_t
generate(const struct target* t, char* x) {
  size_t n = 0, want = rnd(MAXLEN), nwords = 0, len;

  while(t->words[nwords])
    nwords++;

  /* a file starts with its magic number, mostly */
  if(rnd(4) && (t->run == fuzz_elf || t->run == fuzz_pe || t->run == fuzz_coff)) {
    const char* w = t->words[rnd(2)];

    n = str_len(w);
    byte_copy(x, n, w);
  }

  while(n < want) {
    switch(rnd(4)) {
      case 0: x[n++] = (char)rnd(256); break;
      case 1: x[n++] = rnd(2) ? 0 : "aZ09 \n"[rnd(6)]; break;
      default: {
        const char* w = t->words[rnd(nwords)];

        len = str_len(w);

        if(len > MAXLEN - n)
          len = MAXLEN - n;
        byte_copy(&x[n], len, w);
        n += len;
        break;
      }
    }
  }
  return n;
}

static void
show(const char* name, const char* x, size_t n) {
  size_t i;

  buffer_puts(buffer_2, name);
  buffer_puts(buffer_2, ": ");

  for(i = 0; i < n; i++)
    buffer_putxlong0(buffer_2, (unsigned char)x[i], 2);
  buffer_putnlflush(buffer_2);
}

int
main(int argc, char** argv) {
  unsigned long iterations = 20000, seed = 1, it;
  int verbose = 0, ret = 0;
  const char* only = 0;
  char tmp[MAXLEN], *x;
  size_t i, n;

  if(argc > 1 && str_equal(argv[1], "-v")) {
    verbose = 1;
    argv++;
    argc--;
  }

  if(argc > 1)
    only = argv[1];

  if(argc > 2)
    scan_ulong(argv[2], &iterations);

  if(argc > 3)
    scan_ulong(argv[3], &seed);

  for(i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
    const struct target* t = &targets[i];
    int decoder = str_start(t->name, "scan_");

    if(only && !str_equal(only, t->name))
      continue;

    buffer_putsflush(buffer_1, t->name);
    buffer_putsflush(buffer_1, "\n");
    state = seed * 0x9e3779b97f4a7c15ul + 1;

    for(it = 0; it < iterations; it++) {
      n = generate(t, tmp);
      x = alloc(n + decoder);
      byte_copy(x, n, tmp);

      if(decoder)
        x[n] = 0;

      if(verbose)
        show(t->name, x, n);

      if(t->run(x, n)) {
        buffer_puts(buffer_2, "more consumed or put out than given\n");
        show(t->name, x, n);
        ret = 1;
        break;
      }
      alloc_free(x);
    }
  }
  return ret;
}
