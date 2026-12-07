// libycxx raw WASI preview 1 CRT: fallback __main_void forwarding to freestanding C++ _Z4mainv.
extern int _Z4mainv(void);

int __main_void(void) {
  return _Z4mainv();
}
