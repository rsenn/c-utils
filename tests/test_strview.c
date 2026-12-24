#include "unit_test.h"
#include <stdio.h>
#include "../lib/strview.h"
#include "../lib/byte.h"
#include "../lib/fmt.h"
#include "../lib/scan.h"
#include "../lib/utf8.h"

#define EQ_VIEW(lit, v) \
  do { \
    strview w = (v); \
    ASSERT_EQ(sizeof(lit) - 1, w.len); \
    ASSERT_EQ(0, byte_diff(w.str, w.len, lit)); \
  } while(0)

TEST(test_strview_slice) {
  strview v = {"abcde", 5};

  EQ_VIEW("bc", strview_slice(&v, 1, 3));
  EQ_VIEW("de", strview_slice(&v, -2, 5));
  EQ_VIEW("bcd", strview_slice(&v, 1, -1));
  EQ_VIEW("ab", strview_slice(&v, -10, 2)); /* before the start */
  EQ_VIEW("", strview_slice(&v, 3, -10));
  EQ_VIEW("", strview_slice(&v, 9, 10));
  EQ_VIEW("bc", strview_substring(&v, 1, 3));
  EQ_VIEW("d", strview_substring(&v, -2, 4));
  EQ_VIEW("abc", strview_substring(&v, -10, 3));
  EQ_VIEW("", strview_substring(&v, 3, 1));
}

TEST(test_strview_trim) {
  strview v = {"  a b  ", 7}, blank = {"   ", 3};

  EQ_VIEW("a b", strview_trim(&v, " ", 1));
  EQ_VIEW("", strview_trim(&blank, " ", 1));
}

TEST(test_leb128_roundtrip) {
  static const int64 values[] = {0, 1, -1, 63, -64, 64, 127, 128, 16384, -123456789, INT64_MAX, INT64_MIN};
  char buf[FMT_ULEB128];
  size_t i, n;

  for(i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
    uint64 u = 0;
    int64 s = 0;
    strview v;
    size_t pos = 0;

    n = fmt_uleb128(buf, (uint64)values[i]);
    ASSERT_EQ(n, fmt_uleb128(NULL, (uint64)values[i]));
    ASSERT_EQ(n, scan_uleb128n(buf, n, &u));
    ASSERT_EQ(1, u == (uint64)values[i]);
    ASSERT_EQ(0, scan_uleb128n(buf, n - 1, &u)); /* cut short */

    n = fmt_sleb128(buf, values[i]);
    ASSERT_EQ(n, scan_sleb128n(buf, n, &s));
    ASSERT_EQ(1, s == values[i]);

    v.str = buf;
    v.len = n;
    s = 0;
    ASSERT_EQ(n, strview_sleb128(&v, &pos, &s));
    ASSERT_EQ(n, pos);
    ASSERT_EQ(1, s == values[i]);
  }
}

TEST(test_fmt_f64) {
  static const double values[] = {0, -0.0, 1, -1.5, 0.1, 2.5, 1e100, 1e-300, 123456.789, 9.9999999, 1.0 / 3};
  static const char modes[] = "feg";
  char a[512], b[512], f[5] = "%.*f";
  size_t i;
  int m, prec;

  for(i = 0; i < sizeof(values) / sizeof(values[0]); i++)
    for(m = 0; modes[m]; m++)
      for(prec = 0; prec < 12; prec++) {
        f[3] = modes[m];
        snprintf(b, sizeof(b), f, prec, values[i]);
        ASSERT_EQ(strlen(b), fmt_f64(a, sizeof(a), values[i], prec, modes[m]));
        ASSERT_STR_EQUAL(b, a);
      }
}

TEST(test_utf8_utf16) {
  static const unsigned short w[] = {'a', 0xe4, 0xd83d, 0xde00, 0xd800};
  unsigned short back[8];
  char s[32];
  unsigned cp;
  size_t used, n, i;

  n = u8fromu16(s, sizeof(s), w, 5, &used);
  ASSERT_EQ(10, n); /* the lone surrogate becomes U+FFFD */
  ASSERT_EQ(5, used);
  ASSERT_EQ(4, u8tou16(back, 4, s, n, &used));
  ASSERT_EQ(7, used);
  for(i = 0; i < 4; i++)
    ASSERT_EQ(w[i], back[i]);

  ASSERT_EQ(3, u8fromu16(s, 4, w, 5, &used)); /* only whole characters */
  ASSERT_EQ(2, used);
  ASSERT_EQ(-2, u8decode("\xe2\x82", 2, &cp));
  ASSERT_EQ(-1, u8decode("\xc0\xaf", 2, &cp));
  ASSERT_EQ(0, u8encode(s, 0xd800));
}

TESTS(strview) {
  RUN(test_strview_slice);
  RUN(test_strview_trim);
  RUN(test_leb128_roundtrip);
  RUN(test_fmt_f64);
  RUN(test_utf8_utf16);
}
