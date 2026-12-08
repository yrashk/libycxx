#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

static bool expect_str(const char* got, const char* want) {
  if (std::strcmp(got, want) != 0) {
    std::fprintf(stderr, "mismatch: got=[%s] want=[%s]\n", got, want);
    return false;
  }
  return true;
}

int main() {
  char buf[256];

  // %a / %A + subsequent va_list integrity (BUG-T5-B2)
  int n = std::snprintf(buf, sizeof buf, "x=%a y=%d z=%s", 1.5, 0x7fffffff, "hello");
  if (n != 31 || !expect_str(buf, "x=0x1.8p+0 y=2147483647 z=hello"))
    return 1;

  std::snprintf(buf, sizeof buf, "%A|%d|%s", -1.5, -42, "ok");
  if (!expect_str(buf, "-0X1.8P+0|-42|ok"))
    return 2;

  std::snprintf(buf, sizeof buf, "%a|%a|%#.0a|%.2a|%012a|%+a|% a",
                0.0, -0.0, 0.0, 0.0, 1.0, 1.0, 1.0);
  if (!expect_str(buf, "0x0p+0|-0x0p+0|0x0.p+0|0x0.00p+0|0x0000001p+0|+0x1p+0| 0x1p+0"))
    return 3;

  // Hex float ties-to-even rounding & carry into leading digit
  volatile double big = 0x1.fffffffffffffp+0;
  volatile double t_even0 = 0x1.08p+0;
  volatile double t_odd0 = 0x1.18p+0;
  volatile double sub = std::numeric_limits<double>::denorm_min();
  volatile double sub_half = std::numeric_limits<double>::min() / 2.0;
  std::snprintf(buf, sizeof buf, "%.0a|%.1a|%.1a|%.1a|%a|%.0a",
                (double)big, (double)big, (double)t_even0, (double)t_odd0, (double)sub, (double)sub_half);
  if (!expect_str(buf, "0x2p+0|0x2.0p+0|0x1.0p+0|0x1.2p+0|0x0.0000000000001p-1022|0x0p-1022"))
    return 4;

  // Inf / NaN under %a / %A
  volatile double pinf = std::numeric_limits<double>::infinity();
  volatile double qnan = std::numeric_limits<double>::quiet_NaN();
  std::snprintf(buf, sizeof buf, "%a|%A|%a|%A|%06a", (double)pinf, (double)(-pinf), (double)qnan, (double)qnan, (double)pinf);
  if (!expect_str(buf, "inf|-INF|nan|NAN|   inf"))
    return 5;

  // Binary128 %La / %LA + va_list integrity after long double
  volatile long double ld1 = 1.5L;
  volatile long double ldm0 = -0.0L;
  volatile long double ldsub = std::numeric_limits<long double>::denorm_min();
  std::snprintf(buf, sizeof buf, "%La|%LA|%La|%La|%d|%s",
                (long double)ld1, (long double)(-ld1), (long double)ldm0, (long double)ldsub, 99, "tail");
  if (!expect_str(buf, "0x1.8p+0|-0X1.8P+0|-0x0p+0|0x0.0000000000000000000000000001p-16382|99|tail"))
    return 6;

  // IEEE-754 ties-to-even decimal rounding (%.1f, %.2f, %.0f, %.1e, %.2g)
  std::snprintf(buf, sizeof buf, "%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f",
                0.25, 0.35, 0.75, 1.25, 1.35, 0.2500001, 0.15);
  if (!expect_str(buf, "0.2|0.3|0.8|1.2|1.4|0.3|0.1"))
    return 7;

  std::snprintf(buf, sizeof buf, "%.2f|%.2f|%.0f|%.0f|%.0f|%.0f",
                0.625, 0.375, 0.5, 1.5, 2.5, 3.5);
  if (!expect_str(buf, "0.62|0.38|0|2|2|4"))
    return 8;

  std::snprintf(buf, sizeof buf, "%.1e|%.1e|%.2g|%.2g", 2.5e-1, 7.5e-1, 0.25, 0.75);
  if (!expect_str(buf, "2.5e-01|7.5e-01|0.25|0.75"))
    return 9;

  std::snprintf(buf, sizeof buf, "%.0e|%.0e|%.1g|%.1g", 2.5, 3.5, 0.25, 0.75);
  if (!expect_str(buf, "2e+00|4e+00|0.2|0.8"))
    return 10;

  // Dynamic * precision INT_MAX clamp (must not trigger signed overflow in prec + 1)
  int n_big = std::snprintf(buf, 12, "%.*e", std::numeric_limits<int>::max(), 1.5);
  if (n_big != 1000006 || !expect_str(buf, "1.500000000"))
    return 11;

  return 0;
}
