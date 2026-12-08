// libycxx raw WASI preview 1 CRT: fallback __main_argc_argv forwarding to freestanding C++ _Z4mainiPPc.
extern int _Z4mainiPPc(int argc, char** argv);

int __main_argc_argv(int argc, char** argv) {
  return _Z4mainiPPc(argc, argv);
}
