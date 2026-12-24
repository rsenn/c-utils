#include "../scan.h"
#include <time.h>

/* days since 1970-01-01 of a date in the proleptic gregorian calendar; no
 * libc function does this for UTC everywhere (mktime takes local time) */
static long
days_from_civil(long y, unsigned m, unsigned d) {
  long era;
  unsigned yoe, doy, doe;

  y -= m <= 2;
  era = (y >= 0 ? y : y - 399) / 400;
  yoe = (unsigned)(y - era * 400);
  doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;

  return era * 146097 + (long)doe - 719468;
}

/* two digits and, if sep, that character behind them */
static int
field(const char** c, char sep, unsigned* v) {
  unsigned long tmp;

  if(scan_ulong(*c, &tmp) != 2 || (sep && (*c)[2] != sep))
    return 0;

  *v = (unsigned)tmp;
  *c += sep ? 3 : 2;
  return 1;
}

/* "2014-05-27T19:22:16Z", with an optional fraction of a second and "+0200"
 * in place of the Z */
size_t
scan_iso8601(const char* in, struct timespec* t) {
  const char* c;
  unsigned long year, tmp;
  unsigned mon, mday, hour, min, sec;
  long offset = 0, nsec = 0;
  size_t i;

  if(!(c = in))
    return 0;

  if((i = scan_ulong(c, &year)) < 4 || c[i] != '-')
    return 0;
  c += i + 1;

  if(!field(&c, '-', &mon) || !field(&c, 'T', &mday) || !field(&c, ':', &hour) || !field(&c, ':', &min) ||
     !field(&c, 0, &sec) || mon < 1 || mon > 12)
    return 0;

  if(*c == '.') {
    ++c;
    i = scan_ulong(c, &tmp);
    c += i;

    if(i >= 1 && i <= 9) {
      for(; i < 9; ++i)
        tmp *= 10;
      nsec = (long)tmp;
    }
  }

  if(*c == '+' || *c == '-') {
    int east = *c == '+';

    ++c;

    if(scan_ulong(c, &tmp) != 4)
      return 0;
    c += 4;
    offset = (long)(tmp / 100) * 3600 + (long)(tmp % 100) * 60;

    if(!east)
      offset = -offset;
  } else if(*c == 'Z') {
    ++c;
  } else {
    return 0;
  }

  t->tv_sec = (time_t)days_from_civil((long)year, mon, mday) * 86400 + hour * 3600l + min * 60 + sec - offset;
  t->tv_nsec = nsec;
  return (size_t)(c - in);
}
