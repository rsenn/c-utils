#include "../ihex.h"
#include "../slist.h"
#include "../uint32.h"
#include "../byte.h"

size_t
ihex_read_at(ihex_file* ihf, uint32 at, char* x, size_t n) {
  ihex_record* rec;
  uint32 start = 0, base;
  size_t i = 0, p, num;

  if(!(rec = ihex_record_at(ihf, at, &start)))
    return 0;

  base = start - rec->offset;
  p = at - start;

  for(;;) {
    num = rec->length - p;

    if(num > n - i)
      num = n - i;

    byte_copy(&x[i], num, &rec->data[p]);
    i += num;
    at += num;
    p = 0;

    /* the next data record, the list is circular */
    do {
      if(i == n || rec->link.next == &ihf->records)
        return i;

      rec = (ihex_record*)rec->link.next;
      ihex_record_base(rec, &base);
    } while(rec->type != IHEX_DATA);

    /* records out of order end the read, gaps read as zeros */
    if(base + rec->offset < at)
      return i;

    while(i < n && at < base + rec->offset) {
      x[i++] = '\0';
      at++;
    }
  }
}
