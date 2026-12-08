#include <cstdio>

int archive_helper_value();

int main(int argc, char** argv) {
  (void)argv;
  std::printf("archive-main-argc=%d helper=%d\n", argc, archive_helper_value());
  return 42;
}
