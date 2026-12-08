// A private temporary directory for filesystem tests, created and removed with POSIX calls
// only (mkdtemp / nftw), so that setting up and cleaning up does not depend on the
// <filesystem> implementation under test. It is removed on destruction; a failing CHECK aborts
// and leaves it under $TMPDIR (or /tmp) with the prefix "ycxx-fs-".
#pragma once

#include <stdlib.h>
#include <string.h>
#include <unistd.h> // mkdtemp on macOS (where <stdlib.h> declares it only in some modes)
#ifdef __wasi__
#  include <dirent.h>
#  include <errno.h>
#  include <sys/stat.h>
#  include <vector>
#else
#  include <ftw.h>
#endif
#include <stdio.h>
#include <string>

class TmpDir {
public:
  TmpDir() {
#ifdef __wasi__
    static unsigned counter = 0;
    for (unsigned attempt = 0; attempt < 10000; ++attempt) {
      char buf[64];
      snprintf(buf, sizeof buf, "ycxx-fs-%u", ++counter);
      if (mkdir(buf, 0700) == 0) {
        path_ = buf;
        return;
      }
      if (errno != EEXIST) {
        perror("mkdir");
        abort();
      }
    }
    perror("mkdir");
    abort();
#else
    const char* base = getenv("TMPDIR");
    std::string tmpl = std::string(base && *base ? base : "/tmp") + "/ycxx-fs-XXXXXX";
    char buf[4096];
    strncpy(buf, tmpl.c_str(), sizeof buf - 1);
    buf[sizeof buf - 1] = '\0';
    if (!mkdtemp(buf)) {
      perror("mkdtemp");
      abort();
    }
    path_ = buf;
#endif
  }
  ~TmpDir() {
#ifdef __wasi__
    rm_tree(path_);
#else
    nftw(path_.c_str(), &TmpDir::rm, 16, FTW_DEPTH | FTW_PHYS);
#endif
  }
  TmpDir(const TmpDir&) = delete;
  TmpDir& operator=(const TmpDir&) = delete;

  const std::string& str() const { return path_; }
  std::string operator/(const std::string& rel) const { return path_ + "/" + rel; }

private:
#ifdef __wasi__
  static void rm_tree(const std::string& dir) {
    std::vector<std::string> children;
    if (DIR* d = opendir(dir.c_str())) {
      while (struct dirent* ent = readdir(d)) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
          continue;
        children.push_back(dir + "/" + ent->d_name);
      }
      closedir(d);
    }
    for (const std::string& child : children) {
      struct stat st{};
      if (lstat(child.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
        rm_tree(child);
      else
        unlink(child.c_str());
    }
    rmdir(dir.c_str());
  }
#else
  static int rm(const char* p, const struct stat*, int, struct FTW*) {
    ::remove(p);
    return 0;
  }
#endif
  std::string path_;
};

// Write a small file with POSIX stdio (independent of <fstream> and <filesystem>).
inline void write_file(const std::string& p, const std::string& content) {
  FILE* f = fopen(p.c_str(), "wb");
  if (!f) {
    perror(p.c_str());
    abort();
  }
  fwrite(content.data(), 1, content.size(), f);
  fclose(f);
}

inline std::string read_file(const std::string& p) {
  std::string r;
  FILE* f = fopen(p.c_str(), "rb");
  if (!f) return "<missing>";
  char buf[256];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) r.append(buf, n);
  fclose(f);
  return r;
}
