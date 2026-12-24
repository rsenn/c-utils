#include <stdlib.h>
#include "../../lib/errmsg.h"
#include "../../lib/uint16.h"
#include "../../lib/uint32.h"
#include "../../lib/fmt.h"
#include "../../lib/str.h"
#include "../../lib/byte.h"
#include "../../lib/ip4.h"
#include "../../lib/ip6.h"
#include "../../lib/alloc.h"
#include "../../lib/buffer.h"
#include "../../lib/stralloc.h"
#include "../../lib/iopause.h"
#include "../../lib/alloc.h"
#include "dnsopt.h"
#include "dnsprint.h"
#include "../../lib/array.h"
#include "../../lib/dns.h"
#include <errno.h>
#include <string.h>

#define FATAL "dnstrace: fatal: "

void
nomem(void) {
  die(111, FATAL, "out of memory", 0);
}
void
usage(void) {
  die(100, "dnstrace: usage: dnstrace type name rootip ...", 0);
}

static stralloc querystr;
char ipstr[IP6_FMT];
static stralloc tmp;

void
printdomain(const char* d) {
  if(!stralloc_copys(&tmp, ""))
    nomem();

  if(!dns_domain_todot_cat(&tmp, d))
    nomem();
  buffer_put(buffer_1, tmp.s, tmp.len);
}

static struct dns_transmit tx;

int
resolve(char* q, char qtype[2], char ip[16]) {
  struct taia start;
  struct taia stamp;
  struct taia deadline;
  char servers[256];
  iopause_fd x[1];
  int r;

  taia_now(&start);

  byte_zero(servers, 256);
  byte_copy(servers, 16, ip);

  if(dns_transmit_start(&tx, servers, 0, q, qtype, V6any) == -1)
    return -1;

  for(;;) {
    taia_now(&stamp);
    taia_uint(&deadline, 120);
    taia_add(&deadline, &deadline, &stamp);
    dns_transmit_io(&tx, x, &deadline);
    iopause(x, 1, &deadline, &stamp);
    r = dns_transmit_get(&tx, x, &stamp);

    if(r == -1)
      return -1;

    if(r == 1)
      break;
  }

  taia_now(&stamp);
  taia_sub(&stamp, &stamp, &start);
  taia_uint(&deadline, 1);

  if(taia_less(&deadline, &stamp)) {
    buffer_put(buffer_1, querystr.s, querystr.len);
    buffer_puts(buffer_1, "ALERT:took more than 1 second\n");
  }

  return 0;
}

#define AT(a, type, i) (((type*)array_start(&(a)))[i])

struct address {
  char* owner;
  char ip[16];
};

static array address; /* of struct address */

struct ns {
  char* owner;
  char* ns;
};

static array ns; /* of struct ns */

struct query {
  char* owner;
  char type[2];
};

static array query; /* of struct query */

struct qt {
  char* owner;
  char type[2];
  char* control;
  char ip[16];
};

static array qt; /* of struct qt */

/* the number of bytes of the address in a name such as 1.2.3.4, -1 if it is
   none */
static int
dd(const char* q, char ip[4]) {
  int j;

  for(j = 0; j < 4 && *q; j++) {
    unsigned int x = 0, i;

    if(*q > 3)
      return -1;

    for(i = 1; i <= (unsigned int)*q; i++) {
      if(q[i] < '0' || q[i] > '9')
        return -1;

      x = x * 10 + (q[i] - '0');
    }

    if(x > 255)
      return -1;

    ip[j] = x;
    q += 1 + *q;
  }

  return *q ? -1 : j;
}

void
qt_add(const char* q, const char type[2], const char* control, const char ip[16]) {
  struct qt x;
  int i;

  if(!*q)
    return; /* don't ask the roots about
               our artificial . host */

  for(i = 0; i < (int)array_length(&qt, sizeof(struct qt)); ++i)

    if(dns_domain_equal(AT(qt, struct qt, i).owner, q))

      if(dns_domain_equal(AT(qt, struct qt, i).control, control))

        if(byte_equal(AT(qt, struct qt, i).type, 2, type))

          if(byte_equal(AT(qt, struct qt, i).ip, 16, ip))
            return;

  byte_zero(&x, sizeof x);

  if(!dns_domain_copy(&x.owner, q))
    nomem();

  if(!dns_domain_copy(&x.control, control))
    nomem();
  byte_copy(x.type, 2, type);
  byte_copy(x.ip, 16, ip);

  array_catb(&qt, &x, sizeof(x));

  if(array_failed(&qt))
    nomem();
}

void
query_add(const char* owner, const char type[2]) {
  struct query x;
  int i;
  int j;

  for(i = 0; i < (int)array_length(&query, sizeof(struct query)); ++i)

    if(dns_domain_equal(AT(query, struct query, i).owner, owner))

      if(byte_equal(AT(query, struct query, i).type, 2, type))
        return;

  byte_zero(&x, sizeof x);

  if(!dns_domain_copy(&x.owner, owner))
    nomem();
  byte_copy(x.type, 2, type);

  array_catb(&query, &x, sizeof(x));

  if(array_failed(&query))
    nomem();

  for(i = 0; i < (int)array_length(&ns, sizeof(struct ns)); ++i)

    if(dns_domain_suffix(owner, AT(ns, struct ns, i).owner))

      for(j = 0; j < (int)array_length(&address, sizeof(struct address)); ++j)

        if(dns_domain_equal(AT(ns, struct ns, i).ns, AT(address, struct address, j).owner))
          qt_add(owner, type, AT(ns, struct ns, i).owner, AT(address, struct address, j).ip);
}

void
ns_add(const char* owner, const char* server) {
  struct ns x;
  int i;
  int j;

  buffer_put(buffer_1, querystr.s, querystr.len);
  buffer_puts(buffer_1, "NS:");
  printdomain(owner);
  buffer_puts(buffer_1, ":");
  printdomain(server);
  buffer_puts(buffer_1, "\n");

  for(i = 0; i < (int)array_length(&ns, sizeof(struct ns)); ++i)

    if(dns_domain_equal(AT(ns, struct ns, i).owner, owner))

      if(dns_domain_equal(AT(ns, struct ns, i).ns, server))
        return;

  query_add(server, DNS_T_A);

  byte_zero(&x, sizeof x);

  if(!dns_domain_copy(&x.owner, owner))
    nomem();

  if(!dns_domain_copy(&x.ns, server))
    nomem();

  array_catb(&ns, &x, sizeof(x));

  if(array_failed(&ns))
    nomem();

  for(i = 0; i < (int)array_length(&query, sizeof(struct query)); ++i)

    if(dns_domain_suffix(AT(query, struct query, i).owner, owner))

      for(j = 0; j < (int)array_length(&address, sizeof(struct address)); ++j)

        if(dns_domain_equal(server, AT(address, struct address, j).owner))
          qt_add(AT(query, struct query, i).owner, AT(query, struct query, i).type, owner, AT(address, struct address, j).ip);
}

void
address_add(const char* owner, const char ip[16]) {
  struct address x;
  int i;
  int j;

  buffer_put(buffer_1, querystr.s, querystr.len);
  buffer_puts(buffer_1, "A:");
  printdomain(owner);
  buffer_puts(buffer_1, ":");

  if(ip6_isv4mapped(ip))
    buffer_put(buffer_1, ipstr, ip4_fmt(ipstr, ip + 12));
  else
    buffer_put(buffer_1, ipstr, fmt_ip6(ipstr, ip));
  buffer_puts(buffer_1, "\n");

  for(i = 0; i < (int)array_length(&address, sizeof(struct address)); ++i)

    if(dns_domain_equal(AT(address, struct address, i).owner, owner))

      if(byte_equal(AT(address, struct address, i).ip, 16, ip))
        return;

  byte_zero(&x, sizeof x);

  if(!dns_domain_copy(&x.owner, owner))
    nomem();
  byte_copy(x.ip, 16, ip);

  array_catb(&address, &x, sizeof(x));

  if(array_failed(&address))
    nomem();

  for(i = 0; i < (int)array_length(&ns, sizeof(struct ns)); ++i)

    if(dns_domain_equal(AT(ns, struct ns, i).ns, owner))

      for(j = 0; j < (int)array_length(&query, sizeof(struct query)); ++j)

        if(dns_domain_suffix(AT(query, struct query, j).owner, AT(ns, struct ns, i).owner))
          qt_add(AT(query, struct query, j).owner, AT(query, struct query, j).type, AT(ns, struct ns, i).owner, ip);
}

char seed[128];

static char* t1;
static char* t2;
static char* referral;
static char* cname;

static int
typematch(const char rtype[2], const char qtype[2]) {
  return byte_equal(qtype, 2, rtype) || byte_equal(qtype, 2, DNS_T_ANY);
}

void
parsepacket(const char* buf, unsigned int len, const char* d, const char dtype[2], const char* control) {
  char misc[20];
  char header[12];
  unsigned int pos;
  uint16 numanswers;
  unsigned int posanswers;
  uint16 numauthority;
  uint16 numglue;
  uint16 datalen;
  unsigned int rcode;
  int flagout;
  int flagcname;
  int flagreferral;
  int flagsoa;
  int j;
  const char* x;

  pos = dns_packet_copy(buf, len, 0, header, 12);

  if(!pos)
    goto DIE;
  pos = dns_packet_skipname(buf, len, pos);

  if(!pos)
    goto DIE;
  pos += 4;

  uint16_unpack_big(header + 6, &numanswers);
  uint16_unpack_big(header + 8, &numauthority);
  uint16_unpack_big(header + 10, &numglue);

  rcode = header[3] & 15;

  if(rcode && (rcode != 3)) {
    errno = EPROTO;
    goto DIE;
  } /* impossible */

  flagout = 0;
  flagcname = 0;
  flagreferral = 0;
  flagsoa = 0;
  posanswers = pos;

  for(j = 0; j < numanswers; ++j) {
    pos = dns_packet_getname(buf, len, pos, &t1);

    if(!pos)
      goto DIE;
    pos = dns_packet_copy(buf, len, pos, header, 10);

    if(!pos)
      goto DIE;

    if(dns_domain_equal(t1, d))

      if(byte_equal(header + 2, 2, DNS_C_IN))

        if(typematch(header, dtype))
          flagout = 1;
        else if(typematch(header, DNS_T_CNAME)) {
          if(!dns_packet_getname(buf, len, pos, &cname))
            goto DIE;
          flagcname = 1;
        }
    uint16_unpack_big(header + 8, &datalen);
    pos += datalen;
  }

  for(j = 0; j < numauthority; ++j) {
    pos = dns_packet_getname(buf, len, pos, &t1);

    if(!pos)
      goto DIE;
    pos = dns_packet_copy(buf, len, pos, header, 10);

    if(!pos)
      goto DIE;

    if(typematch(header, DNS_T_SOA))
      flagsoa = 1;
    else if(typematch(header, DNS_T_NS)) {
      flagreferral = 1;

      if(!dns_domain_copy(&referral, t1))
        goto DIE;
    }
    uint16_unpack_big(header + 8, &datalen);
    pos += datalen;
  }

  if(!flagcname && !rcode && !flagout && flagreferral && !flagsoa)

    if(dns_domain_equal(referral, control) || !dns_domain_suffix(referral, control)) {
      buffer_put(buffer_1, querystr.s, querystr.len);
      buffer_puts(buffer_1, "ALERT:lame server; refers to ");
      printdomain(referral);
      buffer_puts(buffer_1, "\n");
      return;
    }

  pos = posanswers;

  for(j = 0; j < numanswers + numauthority + numglue; ++j) {
    pos = dns_packet_getname(buf, len, pos, &t1);

    if(!pos)
      goto DIE;
    pos = dns_packet_copy(buf, len, pos, header, 10);

    if(!pos)
      goto DIE;
    uint16_unpack_big(header + 8, &datalen);

    if(dns_domain_suffix(t1, control))

      if(byte_equal(header + 2, 2, DNS_C_IN)) {
        if(typematch(header, DNS_T_NS)) {
          if(!dns_packet_getname(buf, len, pos, &t2))
            goto DIE;
          ns_add(t1, t2);
        } else if(typematch(header, DNS_T_A) && datalen == 4) {
          if(!dns_packet_copy(buf, len, pos, misc + 12, 4))
            goto DIE;
          byte_copy(misc, 12, V4mappedprefix);
          address_add(t1, misc);
        } else if(typematch(header, DNS_T_AAAA) && datalen == 16) {
          if(!dns_packet_copy(buf, len, pos, misc, 16))
            goto DIE;
          address_add(t1, misc);
        }
      }
    pos += datalen;
  }

  if(flagcname) {
    query_add(cname, dtype);
    buffer_put(buffer_1, querystr.s, querystr.len);
    buffer_puts(buffer_1, "CNAME:");
    printdomain(cname);
    buffer_puts(buffer_1, "\n");
    return;
  }

  if(rcode == 3) {
    buffer_put(buffer_1, querystr.s, querystr.len);
    buffer_puts(buffer_1, "NXDOMAIN\n");
    return;
  }

  if(flagout || flagsoa || !flagreferral) {
    if(!flagout) {
      buffer_put(buffer_1, querystr.s, querystr.len);
      buffer_puts(buffer_1, "NODATA\n");
      return;
    }
    pos = posanswers;

    for(j = 0; j < numanswers + numauthority + numglue; ++j) {
      pos = printrecord(&tmp, buf, len, pos, d, dtype);

      if(!pos)
        goto DIE;

      if(tmp.len) {
        buffer_put(buffer_1, querystr.s, querystr.len);
        buffer_puts(buffer_1, "answer:");
        buffer_put(buffer_1, tmp.s, tmp.len); /* includes \n */
      }
    }
    return;
  }

  if(!dns_domain_suffix(d, referral))
    goto DIE;
  buffer_put(buffer_1, querystr.s, querystr.len);
  buffer_puts(buffer_1, "see:");
  printdomain(referral);
  buffer_puts(buffer_1, "\n");
  return;

DIE:
  x = strerror(errno);
  buffer_put(buffer_1, querystr.s, querystr.len);
  buffer_puts(buffer_1, "ALERT:unable to parse response packet; ");
  buffer_puts(buffer_1, x);
  buffer_puts(buffer_1, "\n");
}

int
main(int argc, char** argv) {
  static stralloc out;
  static stralloc fqdn;
  static stralloc udn;
  static char* q;
  char* control;
  char type[2];
  char ip[64];
  int i;
  uint16 u16;

  dns_random_init(seed);
  argv += dnsopt_parse(argc, argv, "type name server...") - 1;

  /* these queries go to servers named here, this only reads DNSCACHEPORT */
  {
    char unused[256];

    dns_resolvconfip(unused);
  }

  if(!stralloc_copys(&querystr, "0:.:.:start:"))
    nomem();
  if(!*argv)
    usage();

  if(!*++argv)
    usage();

  if(!parsetype(*argv, type))
    usage();

  if(!*++argv)
    usage();

  if(!dns_domain_fromdot(&q, *argv, str_len(*argv)))
    nomem();

  query_add(q, type);
  ns_add("", "");

  while(*++argv) {
    if(!stralloc_copys(&udn, *argv))
      nomem();

    if(dns_ip6_qualify(&out, &fqdn, &udn) == -1)
      nomem(); /* XXX */

    for(i = 0; i + 16 <= out.len; i += 16)
      address_add("", out.s + i);
  }

  for(i = 0; i < (int)array_length(&qt, sizeof(struct qt)); ++i) {
    if(!dns_domain_copy(&q, AT(qt, struct qt, i).owner))
      nomem();
    control = AT(qt, struct qt, i).control;

    if(!dns_domain_suffix(q, control))
      continue;
    byte_copy(type, 2, AT(qt, struct qt, i).type);
    byte_copy(ip, 16, AT(qt, struct qt, i).ip);

    if(!stralloc_copys(&querystr, ""))
      nomem();
    uint16_unpack_big(type, &u16);

    if(!stralloc_catulong0(&querystr, u16, 0))
      nomem();

    if(!stralloc_cats(&querystr, ":"))
      nomem();

    if(!dns_domain_todot_cat(&querystr, q))
      nomem();

    if(!stralloc_cats(&querystr, ":"))
      nomem();

    if(!dns_domain_todot_cat(&querystr, control))
      nomem();

    if(!stralloc_cats(&querystr, ":"))
      nomem();

    if(ip6_isv4mapped(ip)) {
      if(!stralloc_catb(&querystr, ipstr, ip4_fmt(ipstr, ip + 12)))
        nomem();
    } else if(!stralloc_catb(&querystr, ipstr, fmt_ip6(ipstr, ip)))
      nomem();

    if(!stralloc_cats(&querystr, ":"))
      nomem();

    buffer_put(buffer_1, querystr.s, querystr.len);
    buffer_puts(buffer_1, "tx\n");
    buffer_flush(buffer_1);

    if(resolve(q, type, ip) == -1) {
      const char* x = strerror(errno);
      buffer_put(buffer_1, querystr.s, querystr.len);
      buffer_puts(buffer_1, "ALERT:query failed; ");
      buffer_puts(buffer_1, x);
      buffer_puts(buffer_1, "\n");
    } else
      parsepacket(tx.packet, tx.packetlen, q, type, control);

    if(dns_domain_equal(q, "\011localhost\0")) {
      buffer_put(buffer_1, querystr.s, querystr.len);
      buffer_puts(buffer_1, "ALERT:some caches do not handle localhost internally\n");
      address_add(q, "\0\0\0\0\0\0\0\0\0\0\377\377\177\0\0\1");
    }

    byte_copy(ip, 12, V4mappedprefix);

    if(dd(q, ip + 12) == 4) {
      buffer_put(buffer_1, querystr.s, querystr.len);
      buffer_puts(buffer_1, "ALERT:some caches do not handle IP addresses internally\n");
      address_add(q, ip);
    }

    buffer_flush(buffer_1);
  }

  exit(0);
}
