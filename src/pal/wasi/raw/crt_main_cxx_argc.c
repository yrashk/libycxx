// libycxx raw WASI preview 1 CRT: fallback _Z4mainiPPc forwarding to C main(int, char**).
extern int main(int argc, char** argv);

int _Z4mainiPPc(int argc, char** argv) {
  return main(argc, argv);
}
