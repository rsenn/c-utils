#define USE_WS2_32 1
#include "../alloc.h"
#include "../socket_internal.h"
#include "../socket.h"
#include "../scan.h"
#include "../buffer.h"
#include "../byte.h"
#include "../dns.h"
#include "../errmsg.h"
#include "../http.h"
#include "../io.h"
#include "../ip4.h"
#include "../str.h"

#include <errno.h>
#include <stdlib.h>

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

int
http_open(http* h, http_req_t type, const char* location) {
  int ret;
  ipv4addr* a;
  stralloc dns;
  uint32 serial = 0;
  size_t len = byte_chrs(location, str_len(location), "\r\n\0", 3);
  /* whether the connection there is can serve this request too */
  int reuse = http_reusable(h);

  if(location[0] != '/') {
    size_t pos;
    pos = str_findb(location, "://", 3);

    unsigned tls = h->tls;
    ipv4port port = h->port;
    int same;

    if(location[pos]) {
      h->tls = len >= 5 && !byte_diff(location, 5, "https");
      location += pos + 3;
    }

    pos = str_chrs(location, "/:", 2);
    same = h->host.len >= pos && !byte_diff(h->host.s, pos, location) && (h->host.len == pos || !h->host.s[pos]);

    /* the address of another host has to be looked up again */
    if(h->host.len && !same)
      byte_zero(&h->addr, sizeof(ipv4addr));

    stralloc_copyb(&h->host, location, pos);

    if(location[pos] == ':') {
      pos += 1;
      pos += scan_ushort(&location[pos], &h->port);
    } else {
      h->port = h->tls ? 443 : 80;
    }

    location += pos;

    if(!same || h->port != port || h->tls != tls)
      reuse = 0;
  }

  if(byte_equal(&h->addr, sizeof(ipv4addr), &IPV4ADDR_ANY)) {
    stralloc_nul(&h->host);
    stralloc_init(&dns);

    if(dns_ip4(&dns, &h->host) == -1) {
      errmsg_warnsys("ERROR: resolving ", h->host.s, ": ", NULL);
      return 0;
    }

    a = (ipv4addr*)dns.s;
    byte_copy(&h->addr, sizeof(ipv4addr), &a->iaddr);
    stralloc_free(&dns);

#ifdef DEBUG_HTTP
    buffer_putspad(buffer_2, "http_get resolved ", 30);
    buffer_putsa(buffer_2, &h->host);
    buffer_puts(buffer_2, " to (");
    buffer_put(buffer_2, ip, fmt_ip4(ip, (const char*)&h->addr));
    buffer_puts(buffer_2, ")");
    buffer_putnlflush(buffer_2);
#endif
  }

  /* what belongs to the earlier requests is not needed any more */
  if(h->keepalive) {
    http_request* r;
    http_response* s;

    while((r = h->request)) {
      h->request = r->next;
      stralloc_free(&r->location);
      stralloc_free(&r->headers);
      stralloc_free(&r->body);
      alloc_free(r);
    }

    while((s = h->response)) {
      h->response = s->next;
      http_response_free(s);
    }
  }

  {
    http_request* req = http_request_new(h);

    req->serial = serial;
    req->type = type;

    /* a URL without a path asks for the root */
    if(location[0] == '\0' || location[0] == '?')
      stralloc_catb(&req->location, "/", 1);

    stralloc_catb(&req->location, location, MIN(len, str_len(location)));
    stralloc_nul(&req->location);
  }

  http_response_new(h);

  h->sent = 0;

  if(reuse) {
    io_onlywantwrite(h->sock);
    return 1;
  }

  /* a kept connection which cannot be used */
  if(h->keepalive && h->sock != -1) {
    http_close(h);
    h->sock = -1;
  }

  h->connected = 0;
  h->q.in.p = h->q.in.n = h->q.out.p = 0;

#ifdef DEBUG_HTTP
  buffer_putspad(buffer_2, "\x1b[1;34mhttp_get\x1b[0m", 30);
  buffer_puts(buffer_2, "location=");
  buffer_putsa(buffer_2, &h->request->location);
  buffer_puts(buffer_2, " host=");
  buffer_putsa(buffer_2, &h->host);
  buffer_puts(buffer_2, " addr=");
  buffer_put(buffer_2, ip, fmt_ip4(ip, (const char*)&h->addr));
  buffer_puts(buffer_2, " port=");
  buffer_putulong(buffer_2, h->port);
  buffer_putnlflush(buffer_2);
#endif

  http_socket(h, h->nonblocking);

  ret = socket_connect4(h->sock, (const char*)&h->addr, h->port);

  if(ret == -1) {
    if(errno == EINPROGRESS) {
      ret = 0;
      errno = 0;
    }
  }

  io_onlywantwrite(h->sock);

#ifdef DEBUG_HTTP
  buffer_putspad(buffer_2, "\x1b[32mhttp_get\x1b[0m", 30);
  buffer_puts(buffer_2, "s=");
  buffer_putlong(buffer_2, h->sock);
  buffer_puts(buffer_2, " ret=");
  buffer_putlong(buffer_2, ret);
  buffer_puts(buffer_2, " addr=");
  buffer_put(buffer_2, ip, fmt_ip4(ip, (const char*)&h->addr));
  buffer_puts(buffer_2, " port=");
  buffer_putulong(buffer_2, h->port);
  buffer_putnlflush(buffer_2);
#endif

  return ret == 0;
}
