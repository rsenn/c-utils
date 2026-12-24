#ifndef DNSPRINT_H
#define DNSPRINT_H

#include "../../lib/stralloc.h"

/* text form of dns packets for dnsq, dnsqr and dnstrace, after djbdns */

/* appends one line for the record at pos of the packet buf[len] to out and
 * returns the position after it, 0 on error. with d only a record of that
 * name and of type qtype (or any) is printed */
unsigned int printrecord_cat(
    stralloc* out, const char* buf, unsigned int len, unsigned int pos, const char* d, const char qtype[2]);

/* like printrecord_cat() but replaces the contents of out */
unsigned int printrecord(
    stralloc* out, const char* buf, unsigned int len, unsigned int pos, const char* d, const char qtype[2]);

/* appends the header, the queries and all records of a packet, 0 on error */
int printpacket_cat(stralloc* out, const char* buf, unsigned int len);

/* a record type given as number or name, 0 if it is neither */
int parsetype(const char* s, char type[2]);

#endif
