#include "../../lib/byte.h"
#include "../../lib/case.h"
#include "../../lib/dns.h"
#include "../../lib/fmt.h"
#include "../../lib/ip4.h"
#include "../../lib/ip6.h"
#include "../../lib/scan.h"
#include "../../lib/uint16.h"
#include "../../lib/uint32.h"
#include "dnsprint.h"
#include <errno.h>

static const struct {
  char name[6];
  const char* type;
} types[] = {
    {"a", DNS_T_A},       {"ns", DNS_T_NS},   {"cname", DNS_T_CNAME}, {"soa", DNS_T_SOA},
    {"ptr", DNS_T_PTR},   {"mx", DNS_T_MX},   {"txt", DNS_T_TXT},     {"hinfo", DNS_T_HINFO},
    {"rp", DNS_T_RP},     {"sig", DNS_T_SIG}, {"key", DNS_T_KEY},     {"aaaa", DNS_T_AAAA},
    {"axfr", DNS_T_AXFR}, {"any", DNS_T_ANY},
};

static char* d;

static int
cat_number(stralloc* out, unsigned long n) {
  return stralloc_catulong0(out, n, 0);
}

/* the name at pos, returns the position after it */
static unsigned int
cat_name(stralloc* out, const char* buf, unsigned int len, unsigned int pos) {
  if(!(pos = dns_packet_getname(buf, len, pos, &d)) || !dns_domain_todot_cat(out, d))
    return 0;

  return pos;
}

/* the data of an unknown type, bytes which are not printable as \ooo */
static int
cat_data(stralloc* out, const char* x, unsigned int n) {
  unsigned int i;

  for(i = 0; i < n; i++) {
    unsigned char c = x[i];

    if(c >= 33 && c <= 126 && c != '\\') {
      if(!stralloc_catb(out, &x[i], 1))
        return 0;
    } else {
      char oct[4];

      oct[0] = '\\';
      oct[1] = '0' + (c >> 6);
      oct[2] = '0' + ((c >> 3) & 7);
      oct[3] = '0' + (c & 7);

      if(!stralloc_catb(out, oct, 4))
        return 0;
    }
  }

  return 1;
}

unsigned int
printrecord_cat(
    stralloc* out, const char* buf, unsigned int len, unsigned int pos, const char* q, const char qtype[2]) {
  char misc[20], ipstr[IP6_FMT];
  const char* x = 0;
  uint16 datalen, type;
  uint32 u32;
  unsigned int end, i;

  if(!(pos = dns_packet_getname(buf, len, pos, &d)) || !(pos = dns_packet_copy(buf, len, pos, misc, 10)))
    return 0;

  uint16_unpack_big(misc + 8, &datalen);

  if((end = pos + datalen) > len)
    goto proto;

  if(q) {
    if(!dns_domain_equal(d, q))
      return end;

    if(byte_diff(qtype, 2, misc) && byte_diff(qtype, 2, DNS_T_ANY))
      return end;
  }

  uint32_unpack_big(misc + 4, &u32);

  if(!dns_domain_todot_cat(out, d) || !stralloc_cats(out, " ") || !cat_number(out, u32))
    return 0;

  if(byte_diff(misc + 2, 2, DNS_C_IN))
    return stralloc_cats(out, " weird class\n") ? end : 0;

  if(byte_equal(misc, 2, DNS_T_NS))
    x = " NS ";
  else if(byte_equal(misc, 2, DNS_T_PTR))
    x = " PTR ";
  else if(byte_equal(misc, 2, DNS_T_CNAME))
    x = " CNAME ";

  if(x) {
    if(!stralloc_cats(out, x) || !(pos = cat_name(out, buf, len, pos)))
      return 0;

  } else if(byte_equal(misc, 2, DNS_T_MX)) {
    if(!(pos = dns_packet_copy(buf, len, pos, misc, 2)))
      return 0;

    uint16_unpack_big(misc, &type);

    if(!stralloc_cats(out, " MX ") || !cat_number(out, type) || !stralloc_cats(out, " ") ||
       !(pos = cat_name(out, buf, len, pos)))
      return 0;

  } else if(byte_equal(misc, 2, DNS_T_SOA)) {
    if(!stralloc_cats(out, " SOA ") || !(pos = cat_name(out, buf, len, pos)) || !stralloc_cats(out, " ") ||
       !(pos = cat_name(out, buf, len, pos)))
      return 0;

    for(i = 0; i < 5; i++) {
      if(!(pos = dns_packet_copy(buf, len, pos, misc, 4)))
        return 0;

      uint32_unpack_big(misc, &u32);

      if(!stralloc_cats(out, " ") || !cat_number(out, u32))
        return 0;
    }

  } else if(byte_equal(misc, 2, DNS_T_A) || byte_equal(misc, 2, DNS_T_AAAA)) {
    int v6 = byte_equal(misc, 2, DNS_T_AAAA);
    size_t n;

    if(datalen != (v6 ? 16 : 4))
      goto proto;

    if(!(pos = dns_packet_copy(buf, len, pos, misc, datalen)))
      return 0;

    n = v6 ? fmt_ip6(ipstr, misc) : fmt_ip4(ipstr, misc);

    if(!stralloc_cats(out, v6 ? " AAAA " : " A ") || !stralloc_catb(out, ipstr, n))
      return 0;

  } else {
    uint16_unpack_big(misc, &type);

    if(!stralloc_cats(out, " ") || !cat_number(out, type) || !stralloc_cats(out, " ") ||
       !cat_data(out, buf + pos, datalen))
      return 0;

    pos = end;
  }

  if(!stralloc_cats(out, "\n"))
    return 0;

  if(pos != end)
    goto proto;

  return end;

proto:
  errno = EPROTO;
  return 0;
}

unsigned int
printrecord(
    stralloc* out, const char* buf, unsigned int len, unsigned int pos, const char* q, const char qtype[2]) {
  if(!stralloc_copys(out, ""))
    return 0;

  return printrecord_cat(out, buf, len, pos, q, qtype);
}

int
printpacket_cat(stralloc* out, const char* buf, unsigned int len) {
  static const char* const sections[] = {"answer: ", "authority: ", "additional: "};
  char data[12];
  uint16 num[4], type;
  unsigned int pos, i, j;

  if(!(pos = dns_packet_copy(buf, len, 0, data, 12)))
    return 0;

  for(i = 0; i < 4; i++)
    uint16_unpack_big(data + 4 + 2 * i, &num[i]);

  if(!cat_number(out, len) || !stralloc_cats(out, " bytes, "))
    return 0;

  for(i = 0; i < 4; i++)
    if(!cat_number(out, num[i]) || !stralloc_cats(out, i < 3 ? "+" : " records"))
      return 0;

  if((data[2] & 128) && !stralloc_cats(out, ", response"))
    return 0;

  if((data[2] & 120) && !stralloc_cats(out, ", weird op"))
    return 0;

  if((data[2] & 4) && !stralloc_cats(out, ", authoritative"))
    return 0;

  if((data[2] & 2) && !stralloc_cats(out, ", truncated"))
    return 0;

  if((data[2] & 1) && !stralloc_cats(out, ", weird rd"))
    return 0;

  if((data[3] & 128) && !stralloc_cats(out, ", weird ra"))
    return 0;

  {
    const char* rcode;

    switch(data[3] & 15) {
      case 0: rcode = ", noerror"; break;
      case 3: rcode = ", nxdomain"; break;
      case 4: rcode = ", notimp"; break;
      case 5: rcode = ", refused"; break;
      default: rcode = ", weird rcode"; break;
    }

    if(!stralloc_cats(out, rcode))
      return 0;
  }

  if((data[3] & 112) && !stralloc_cats(out, ", weird z"))
    return 0;

  if(!stralloc_cats(out, "\n"))
    return 0;

  for(i = 0; i < num[0]; i++) {
    if(!stralloc_cats(out, "query: ") || !(pos = dns_packet_getname(buf, len, pos, &d)) ||
       !(pos = dns_packet_copy(buf, len, pos, data, 4)))
      return 0;

    if(byte_diff(data + 2, 2, DNS_C_IN)) {
      if(!stralloc_cats(out, "weird class"))
        return 0;
    } else {
      uint16_unpack_big(data, &type);

      if(!cat_number(out, type) || !stralloc_cats(out, " ") || !dns_domain_todot_cat(out, d))
        return 0;
    }

    if(!stralloc_cats(out, "\n"))
      return 0;
  }

  for(i = 0; i < 3; i++)
    for(j = 0; j < num[i + 1]; j++)
      if(!stralloc_cats(out, sections[i]) || !(pos = printrecord_cat(out, buf, len, pos, 0, 0)))
        return 0;

  if(pos != len) {
    errno = EPROTO;
    return 0;
  }

  return 1;
}

int
parsetype(const char* s, char type[2]) {
  unsigned long u;
  size_t i;

  if(*s && !s[scan_ulong(s, &u)]) {
    uint16_pack_big(type, u);
    return 1;
  }

  for(i = 0; i < sizeof(types) / sizeof(types[0]); i++)
    if(case_equals(s, types[i].name)) {
      byte_copy(type, 2, types[i].type);
      return 1;
    }

  return 0;
}
