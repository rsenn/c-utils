#include "../buffer.h"
#include "../byte.h"
#include "../scan.h"

ssize_t
buffer_get_token(buffer* b, char* x, size_t n, const char* charset, size_t setlen) {
  size_t bytes;
  ssize_t r;

  if((ssize_t)n < 0)
    n = (ssize_t)(((size_t)-1) >> 1);

  if(setlen == 1) {
    for(bytes = 0; bytes < n;) {
      ssize_t i;

      if((r = buffer_feed(b)) <= 0)
        return r < 0 ? -1 : bytes;

      if(r > (ssize_t)(n - bytes))
        r = n - bytes;

      /* byte_ccopy() counts the delimiter it stopped at, which may be the
         last byte of what is buffered */
      i = byte_ccopy(x + bytes, r, buffer_PEEK(b), (unsigned char)charset[0]);

      if(i > 0 && x[bytes + i - 1] == charset[0]) {
        buffer_SKIP(b, i);
        return bytes + i;
      }

      bytes += r;
      buffer_SKIP(b, r);
    }
  } else {
    for(bytes = 0; bytes < n; ++bytes) {

      if((r = buffer_getc(b, x)) < 0)
        return r;

      if(r == 0) {
        *x = 0;
        break;
      }

      if(byte_chr(charset, setlen, *x) < setlen)
        break;

      ++x;
    }
  }

  return (ssize_t)bytes;
}
