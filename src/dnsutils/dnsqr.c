#include <stdlib.h>
#include "../../lib/errmsg.h"
#include "../../lib/uint16.h"
#include "../../lib/buffer.h"
#include "../../lib/scan.h"
#include "../../lib/str.h"
#include "../../lib/byte.h"
#include "../../lib/iopause.h"
#include "dnsopt.h"
#include "dnsprint.h"
#include "../../lib/dns.h"
#include <errno.h>
#include <string.h>

#define FATAL "dnsqr: fatal: "

void
usage(void) {
  die(100, "dnsqr: usage: dnsqr type name", 0);
}
void
oops(void) {
  diesys(111, FATAL, "unable to parse: ", 0);
}

char type[2];
static char* q;

static stralloc out;

static char seed[128];

int
main(int argc, char** argv) {
  uint16 u16;

  dns_random_init(seed);
  argv += dnsopt_parse(argc, argv, "type name") - 1;

  if(!*argv)
    usage();

  if(!*++argv)
    usage();

  if(!parsetype(*argv, type))
    usage();

  if(!*++argv)
    usage();

  if(!dns_domain_fromdot(&q, *argv, str_len(*argv)))
    oops();

  if(*++argv)
    usage();

  if(!stralloc_copys(&out, ""))
    oops();
  uint16_unpack_big(type, &u16);

  if(!stralloc_catulong0(&out, u16, 0))
    oops();

  if(!stralloc_cats(&out, " "))
    oops();

  if(!dns_domain_todot_cat(&out, q))
    oops();

  if(!stralloc_cats(&out, ":\n"))
    oops();

  if(dns_resolve(q, type) == -1) {
    if(!stralloc_cats(&out, strerror(errno)))
      oops();

    if(!stralloc_cats(&out, "\n"))
      oops();
  } else {
    if(dns_resolve_tx.packetlen < 4)
      oops();
    dns_resolve_tx.packet[2] &= ~1;
    dns_resolve_tx.packet[3] &= ~128;

    if(!printpacket_cat(&out, dns_resolve_tx.packet, dns_resolve_tx.packetlen))
      oops();
  }

  buffer_putflush(buffer_1, out.s, out.len);
  exit(0);
}
