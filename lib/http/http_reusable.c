#define USE_WS2_32 1
#include "../socket_internal.h"
#include "../http.h"
#include "../byte.h"
#include "../case.h"
#include <errno.h>

#ifndef MSG_DONTWAIT
#define MSG_DONTWAIT 0 /* the socket is non-blocking then */
#endif

/* 1 if the connection can take another request: keepalive is set, the last
 * response was read to its end, the server did not ask to close and nothing has
 * arrived since */
int
http_reusable(http* h) {
  http_response* r = h->response;
  const char* v;
  size_t n = 0;
  char c;

  if(!h->keepalive || h->sock == -1 || !h->connected || r == NULL || r->status != HTTP_STATUS_FINISH)
    return 0;

  if(r->headers_len < 8 || byte_diff(r->data.s, 8, "HTTP/1.1"))
    return 0;

  v = http_get_header(r->data.s, r->headers_len, "Connection", &n);

  if(v && n >= 5 && !case_diffb(v, 5, "close"))
    return 0;

  if(buffer_LEN(&h->q.in))
    return 0;

  /* a closed connection is readable, and so is one with unexpected data */
  return recv(h->sock, &c, 1, MSG_PEEK | MSG_DONTWAIT) == -1;
}
