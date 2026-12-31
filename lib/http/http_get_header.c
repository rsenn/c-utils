#include "../http.h"
#include "../case.h"
#include "../byte.h"
#include "../scan.h"
#include "../str.h"

strview
http_get_header(const char* data, size_t n, const char* name) {
  size_t len, p, namelen = str_len(name);
  const char* x;

  if((p = byte_chr(data, n, '\n')) < n)
    ++p;

  for(len = n - p, x = &data[p]; len > 0;) {
    if((p = byte_chr(x, len, ':')) == namelen && !case_diffb(name, p, x)) {
      x += p;
      len -= p;

      if(len > 0) {
        x++;
        len--;
      }

      p = scan_whitenskip(x, len);
      x += p;
      len -= p;

      return (strview){x, byte_chrs(x, len, "\r\n", 2)};
    }

    p = byte_chr(x, len, '\n');
    x += p;
    len -= p;

    if(len > 0) {
      x++;
      len--;
    }
  }

  return (strview){0, 0};
}
