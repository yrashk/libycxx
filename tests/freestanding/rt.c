/* Minimal bare-metal runtime for the freestanding check: the four memory functions that both
 * GCC and Clang may emit calls to even with -ffreestanding, and an entry point. */
typedef __SIZE_TYPE__ size_t;
void* memcpy(void* d, const void* s, size_t n) { unsigned char* a = d; const unsigned char* b = s; while (n--) *a++ = *b++; return d; }
void* memmove(void* d, const void* s, size_t n) {
  unsigned char* a = d; const unsigned char* b = s;
  if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; }
  return d;
}
void* memset(void* d, int c, size_t n) { unsigned char* a = d; while (n--) *a++ = (unsigned char)c; return d; }
int memcmp(const void* x, const void* y, size_t n) {
  const unsigned char* a = x; const unsigned char* b = y;
  for (; n; --n, ++a, ++b) if (*a != *b) return *a - *b;
  return 0;
}
int ycxx_freestanding_main(void);
volatile int ycxx_result;
#ifdef __wasm__
/* WebAssembly has no 128-bit multiply or shift instructions; Clang lowers __int128
 * arithmetic in floating-point <charconv> to these compiler-rt helpers. */
unsigned __int128 __ashlti3(unsigned __int128 a, int b) {
  unsigned long long lo = (unsigned long long)a, hi = (unsigned long long)(a >> 64);
  unsigned int s = (unsigned int)b & 127u;
  if (s == 0) return a;
  if (s >= 64) { hi = lo << (s - 64); lo = 0; }
  else { hi = (hi << s) | (lo >> (64 - s)); lo <<= s; }
  return ((unsigned __int128)hi << 64) | lo;
}
unsigned __int128 __lshrti3(unsigned __int128 a, int b) {
  unsigned long long lo = (unsigned long long)a, hi = (unsigned long long)(a >> 64);
  unsigned int s = (unsigned int)b & 127u;
  if (s == 0) return a;
  if (s >= 64) { lo = hi >> (s - 64); hi = 0; }
  else { lo = (lo >> s) | (hi << (64 - s)); hi >>= s; }
  return ((unsigned __int128)hi << 64) | lo;
}
unsigned __int128 __multi3(unsigned __int128 a, unsigned __int128 b) {
  unsigned long long alo = (unsigned long long)a, ahi = (unsigned long long)(a >> 64);
  unsigned long long blo = (unsigned long long)b, bhi = (unsigned long long)(b >> 64);
  unsigned long long a0 = alo & 0xffffffffull, a1 = alo >> 32;
  unsigned long long b0 = blo & 0xffffffffull, b1 = blo >> 32;
  unsigned long long p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
  unsigned long long mid = (p00 >> 32) + (p01 & 0xffffffffull) + (p10 & 0xffffffffull);
  unsigned long long lo = (p00 & 0xffffffffull) | (mid << 32);
  unsigned long long hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32) + alo * bhi + ahi * blo;
  return ((unsigned __int128)hi << 64) | lo;
}
void _start(void) { ycxx_result = ycxx_freestanding_main(); }
#else
void _start(void) { ycxx_result = ycxx_freestanding_main(); for (;;) {} }
#endif
