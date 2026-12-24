/**
 * @defgroup   fmt
 * @brief      FMT module.
 * @{
 */
/* this header file comes from libowfat, http://www.fefe.de / libowfat/ */
#ifndef FMT_H
#define FMT_H

#include <stddef.h>
#include <time.h>
#include "uint32.h"
#include "uint64.h"

#ifdef __cplusplus
extern "C" {
#endif
/*typedef size_t fmt_function(char*, void*, void*, void*, void*);

typedef struct {
  fmt_function* func;
  enum { FMT_CALL_INTEGRAL, FMT_CALL_STR, FMT_CALL_BYTEBUF } arg;

  union {
    struct {
      char* x;
      uintptr_t n;
    };
    struct {
      uintptr_t c;
      uintptr_t z;
    };
    void* args[4];
  };
} formatter;
*/
#define FMT_LONG 41  /* enough space to hold -2^127 in decimal, plus \0 */
#define FMT_ULONG 40 /* enough space to hold 2^128 - 1 in decimal, plus \0 */
#define FMT_8LONG \
  44 /* enough space to hold 2^128 - 1 in octal, plus \0 \
      */
#define FMT_XLONG \
  33 /* enough space to hold 2^128 - 1 in hexadecimal, plus \0 \
      */
#define FMT_LEN ((char*)0) /* convenient abbreviation */

#define FMT_ISO8601 63
/* The formatting routines do not append \0!
 * Use them like this: buf[fmt_ulong(buf, number)] = 0; */

/* convert signed src integer -23 to ASCII '-','2','3', return length.
 * If dest is not NULL, write result to dest */
size_t fmt_long(char* dest, signed long src);

/* convert unsigned src integer 23 to ASCII '2','3', return length.
 * If dest is not NULL, write result to dest */
size_t fmt_ulong(char* dest, unsigned long src);

/* convert unsigned src integer 0x23 to ASCII '2','3', return length.
 * If dest is not NULL, write result to dest */
size_t fmt_xlong(char* dest, unsigned long src);

/* convert unsigned src integer 023 to ASCII '2','3', return length.
 * If dest is not NULL, write result to dest */
size_t fmt_8long(char* dest, unsigned long src);

/* like fmt_8long for uint64, where long has 32 bits */
size_t fmt_8longlong(char* dest, uint64 src);

#define fmt_uint(dest, src) fmt_ulong(dest, src)
#define fmt_int(dest, src) fmt_long(dest, src)
#define fmt_xint(dest, src) fmt_xlong(dest, src)
#define fmt_8int(dest, src) fmt_8long(dest, src)

/* Like fmt_ulong, but prepend '0' while length is smaller than padto.
 * Does not truncate! */
size_t fmt_ulong0(char*, unsigned long src, size_t padto);

#define fmt_uint0(buf, src, padto) fmt_ulong0(buf, src, padto)

/* convert src double 1.7 to ASCII '1','.','7', return length.
 * If dest is not NULL, write result to dest */
size_t fmt_double(char* dest, double d, int max, int prec);

/* if src is negative, write '-' and return 1.
 * if src is positive, write '+' and return 1.
 * otherwise return 0 */
size_t fmt_plusminus(char* dest, int src);

/* if src is negative, write '-' and return 1.
 * otherwise return 0. */
size_t fmt_minus(char* dest, int src);

/* copy str to dest until \0 byte, return number of copied bytes. */
size_t fmt_str(char* dest, const char* src);

/* copy str to dest until \0 byte or limit bytes copied.
 * return number of copied bytes. */
size_t fmt_strn(char* dest, const char* src, size_t limit);

/* "foo" -> "  foo"
 * write padlen - srclen spaces, if that is >= 0.  Then copy srclen
 * characters from src.  Truncate only if total length is larger than
 * maxlen.  Return number of characters written. */
size_t
fmt_pad(char* dest, const char* src, size_t srclen, size_t padlen, size_t maxlen);

/* "foo" -> "foo  "
 * append padlen - srclen spaces after dest, if that is >= 0.  Truncate
 * only if total length is larger than maxlen.  Return number of
 * characters written. */
size_t fmt_fill(char* dest, size_t srclen, size_t padlen, size_t maxlen);

/* 1 -> "1", 4900 -> "4.9k", 2300000 -> "2.3M" */
size_t fmt_human(char* dest, uint64 l);

/* write a 64-bit float */
size_t fmt_f64(char* dest, size_t cap, double d, int prec, char mode);

#define FMT_ULEB128 10 /* max encoded length of a uint64 (ceil(64 / 7)) */
#define FMT_SLEB128 10 /* max encoded length of a int64 (ceil(64 / 7)) */

/* encode src as ULEB128 or SLEB128; write to dest if non-NULL.
   returns the number of bytes that were (or would be) written. */
size_t fmt_uleb128(char* dest, uint64 src);
size_t fmt_sleb128(char* dest, int64 src);

/* Bounded variants: never write past dest[n) when dest != NULL.
   Returns the full encoded length that would be written (so caller can
   detect truncation/overflow via ret > n). */
size_t fmt_uleb128n(char* dest, size_t len, uint64 src);
size_t fmt_sleb128n(char* dest, size_t len, int64 src);

/* 1 -> "1", 4900 -> "4.8k", 2300000 -> "2.2M" */
size_t fmt_humank(char* dest, uint64 l);

/* "Sun, 06 Nov 1994 08:49:37 GMT" */
size_t fmt_httpdate(char* dest, time_t t);

#define FMT_UTF8 5
#define FMT_ASN1LENGTH 17 /* enough space to hold 2^128 - 1 */
#define FMT_ASN1TAG 19    /* enough space to hold 2^128 - 1 */
/* some variable length encodings for integers */
size_t fmt_utf8(char* dest, uint32 n); /* can store 0 - 0x7fffffff */
size_t fmt_asn1derlength(
    char* dest,
    uint64 l); /* 0 - 0x7f: 1 byte, above that 1 + bytes_needed bytes */
size_t fmt_asn1dertag(
    char* dest,
    uint64 l); /* 1 byte for each 7 bits; upper bit = more bytes coming */

/* internal functions, may be independently useful */
char fmt_tohex(char c);
extern const char fmt_hexchars[16];

/* bcc32c is clang and has variadic macros, the classic Borland ones have not */
#if(defined(__BORLANDC__) && !defined(__clang__)) || defined(__LCC__)
#define fmt_strm(b, args) fmt_strm_internal(b, args, (char*)0)
#else
#define fmt_strm(b, ...) fmt_strm_internal(b, __VA_ARGS__, (char*)0)
#endif

size_t fmt_strm_internal(char* dest, ...);

#ifndef MAX_ALLOCA
#define MAX_ALLOCA 100000
#endif

#if(defined(__BORLANDC__) && !defined(__clang__)) || defined(__LCC__)
#define fmt_strm_alloca(a, args) \
  ({ \
    size_t len = fmt_strm((char*)0, a, args) + 1; \
    char* c = (len < MAX_ALLOCA ? alloca(len) : 0); \
    if(c) \
      c[fmt_strm(c, a, args)] = 0; \
    c; \
  })
#else
#define fmt_strm_alloca(a, ...) \
  ({ \
    size_t len = fmt_strm((char*)0, a, __VA_ARGS__) + 1; \
    char* c = (len < MAX_ALLOCA ? alloca(len) : 0); \
    if(c) \
      c[fmt_strm(c, a, __VA_ARGS__)] = 0; \
    c; \
  })
#endif

size_t fmt_ulonglong(char* dest, uint64 i);
size_t fmt_longlong(char* dest, int64 i);
size_t fmt_xlonglong(char* dest, uint64 x);
size_t fmt_octal(char* dest, uint64 o);

unsigned int fmt_2digits(char* dest, int);
void fmt_oct3(char* dest, unsigned char);
void fmt_hex2(char* dest, unsigned char);

size_t fmt_escapecharquotedprintable(char* dest, int ch);
size_t fmt_escapecharquotedprintableutf8(char* dest, int ch);
size_t fmt_escapecharnonprintable(char* dest, int c);

size_t fmt_hexb(void* out, const void* d, size_t len);
size_t fmt_hexbs(void* out, const void* d, size_t len);

size_t fmt_xmlescape(char* dest, int ch);

size_t fmt_escapecharc(char* dest, int ch);
size_t fmt_escapecharcx(char* dest, int chr);

size_t fmt_escapecharshell(char* dest, int ch);
size_t fmt_escapecharquotedshell(char*, int ch);
size_t fmt_escapechardoublequotedshell(char* dest, int ch);

size_t fmt_escapecharjson(char* dest, uint32 ch);
size_t fmt_escapecharjsonq(char* dest, int ch, int quote);
size_t fmt_varint(char* dest, unsigned long long l);
size_t fmt_pb_tag(char* dest, size_t fieldno, unsigned char type);
size_t fmt_pb_type0_int(char* dest, unsigned long long l);
size_t fmt_pb_type0_sint(char* dest, signed long long l);
size_t fmt_pb_type1_double(char* dest, double d);
size_t fmt_pb_type1_fixed64(char* dest, uint64 l);
size_t fmt_pb_type2_string(char* dest, const char* s, size_t l);
size_t fmt_pb_type5_float(char* dest, float f);
size_t fmt_pb_type5_fixed32(char* dest, uint32 l);
size_t fmt_pb_int(char* dest, size_t fieldno, unsigned long long l);
size_t fmt_pb_sint(char* dest, size_t fieldno, signed long long l);
size_t fmt_pb_double(char* dest, size_t fieldno, double d);
size_t fmt_pb_float(char* dest, size_t fieldno, float f);
size_t fmt_pb_string(char* dest, size_t fieldno, const char* s, size_t l);
size_t fmt_netstring(char* dest, const char* src, size_t len);
size_t fmt_escapecharhtml(char* dest, uint32 ch);
static inline size_t fmt_copybytes(char* dest, const char* src, size_t n) {
  if (dest) { size_t i; for (i = 0; i < n; ++i) dest[i] = src[i]; }
  return n;
}

#ifdef TAI_H
size_t fmt_tai(char* dest, const struct tai* ta);
#endif
size_t fmt_iso8601(char* dest, time_t t);

size_t fmt_repeat(char* dest, const char* src, int n);

size_t fmt_escapecharxml(char*, unsigned int ch);

size_t fmt_xlong0(char*, size_t num, size_t n);

size_t fmt_escapecharcontrol(char*, int c);

size_t fmt_xlong0u(char*, size_t num, size_t n);
size_t fmt_xlongu(char*, unsigned long i);

#ifdef __cplusplus
}
#endif
#endif /* defined FMT_H */
/** @} */
