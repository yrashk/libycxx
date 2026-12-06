// Verify raw-WASI <cstdio>, std::getenv, and soft <cmath> runtime support on wasm64-wasip1.
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

static bool near(double a, double b, double tol = 1e-9) {
  double d = a - b;
  if (d < 0.0)
    d = -d;
  return d <= tol;
}

int main() {
  // 1. <cstdio>: printf, fputs, fprintf, snprintf, puts, fflush
  std::printf("fmt:%s:%d:%lld:%zu:%x:%.2f:%c\n",
              "ok", -42, -9000000000000LL, static_cast<std::size_t>(64), 0x2au, 3.25, 'Z');
  std::fputs("fputs:line\n", stdout);
  std::puts("puts:line");
  std::fprintf(stderr, "err:%s:%d\n", "stdio", 7);

  char buf[64]{};
  int n = std::snprintf(buf, sizeof buf, "%p:%#x:%04d", static_cast<void*>(buf), 0x1au, 5);
  if (n <= 0 || std::strncmp(buf, "0x", 2) != 0)
    return 1;
  if (std::fflush(stdout) != 0)
    return 2;

  // High-precision %f / %e streaming (>512 bytes) and formatting flags.
  char big[1024]{};
  int nf = std::snprintf(big, sizeof big, "%.600f", 1.5);
  if (nf != 602 || std::strlen(big) != 602 || std::strncmp(big, "1.5000", 6) != 0 ||
      big[601] != '0')
    return 15;
  int ne = std::snprintf(big, sizeof big, "%.600e", 1.5);
  if (ne != 606 || std::strlen(big) != 606 || std::strncmp(big, "1.5000", 6) != 0 ||
      std::strcmp(big + 602, "e+00") != 0)
    return 16;
  if (std::snprintf(buf, sizeof buf, "%+012.2e", 1.5) != 12 ||
      std::strcmp(buf, "+0001.50e+00") != 0)
    return 17;
  if (std::snprintf(buf, sizeof buf, "%-8.2f|", 1.5) != 9 ||
      std::strcmp(buf, "1.50    |") != 0)
    return 18;
  if (std::snprintf(buf, sizeof buf, "%.2g:%.1f:%.1f:%.1f:%.2Lf",
                    1.5, -0.0, std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::quiet_NaN(), 2.25L) <= 0 ||
      std::strcmp(buf, "1.5:-0.0:inf:nan:2.25") != 0)
    return 19;
  if (std::snprintf(big, sizeof big, "%.2f", DBL_MAX) <= 300)
    return 20;
  if (std::snprintf(buf, sizeof buf, "%.2e", DBL_TRUE_MIN) <= 0 ||
      std::strncmp(buf, "4.94e-324", 9) != 0)
    return 21;

  // 2. <cstdlib>: std::getenv (present, empty, prefix collision, embedded '=', missing)
  const char* v_key = std::getenv("TEST_KEY");
  const char* v_empty = std::getenv("EMPTY");
  const char* v_foo = std::getenv("FOO");
  const char* v_foobar = std::getenv("FOOBAR");
  const char* v_missing = std::getenv("NO_SUCH_VAR");
  if (!v_key || std::strcmp(v_key, "hello=world") != 0)
    return 3;
  if (!v_empty || std::strcmp(v_empty, "") != 0)
    return 4;
  if (!v_foo || std::strcmp(v_foo, "1") != 0)
    return 5;
  if (!v_foobar || std::strcmp(v_foobar, "2") != 0)
    return 6;
  if (v_missing != nullptr)
    return 7;

  // 3. <cmath>: runtime calls with volatile inputs (no libm.a on wasm64-wasip1)
  volatile double vx = 0.5;
  volatile double vy = 3.0;
  volatile double vz = 4.0;
  double x = vx;
  double y = vy;
  double z = vz;

  if (!near(std::sin(x) * std::sin(x) + std::cos(x) * std::cos(x), 1.0))
    return 8;
  if (!near(std::log(std::exp(x)), x))
    return 9;
  if (!near(std::sqrt(z), 2.0))
    return 10;
  if (!near(std::hypot(y, z), 5.0))
    return 11;
  if (!near(std::fma(y, z, x), 12.5))
    return 12;
  if (!near(std::pow(2.0, y), 8.0))
    return 13;
  if (!near(std::fmod(7.5, y), 1.5))
    return 14;

  // Runtime std::nexttoward(float|double, long double) without binary128 soft-float libcalls.
  volatile double v1 = 1.0;
  volatile double v0 = 0.0;
  volatile double vn = -1.0;
  volatile float vf1 = 1.0f;
  volatile float vf0 = 0.0f;
  if (std::nexttoward(static_cast<double>(v1), 2.0L) != 1.0 + DBL_EPSILON)
    return 22;
  if (std::nexttoward(static_cast<double>(v1), 1.0L) != 1.0)
    return 23;
  if (std::nexttoward(static_cast<double>(v1), 0.0L) != 1.0 - DBL_EPSILON * 0.5)
    return 24;
  if (std::nexttoward(static_cast<double>(vn), -2.0L) != -1.0 - DBL_EPSILON)
    return 25;
  if (std::nexttoward(static_cast<double>(v0), 1.0L) != DBL_TRUE_MIN)
    return 26;
  if (std::nexttoward(static_cast<double>(v0), -1.0L) != -DBL_TRUE_MIN)
    return 27;
  if (!std::signbit(std::nexttoward(static_cast<double>(v0), -0.0L)))
    return 28;
  if (std::nexttoward(static_cast<float>(vf1), 2.0L) != 1.0f + FLT_EPSILON)
    return 29;
  if (std::nexttoward(static_cast<float>(vf1), 1.0L) != 1.0f)
    return 30;
  if (std::nexttoward(static_cast<float>(vf1), 0.0L) != 1.0f - FLT_EPSILON * 0.5f)
    return 31;
  if (std::nexttoward(static_cast<float>(vf0), 1.0L) != FLT_TRUE_MIN)
    return 32;
  if (!std::isnan(std::nexttoward(static_cast<double>(v1),
                                  std::numeric_limits<long double>::quiet_NaN())))
    return 33;
  volatile double vnan = std::numeric_limits<double>::quiet_NaN();
  if (!std::isnan(std::nexttoward(static_cast<double>(vnan), 2.0L)))
    return 34;

  return 0;
}
