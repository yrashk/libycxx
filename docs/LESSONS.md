# Lessons

Time we lost, and the way out we found. Read this before you start (AGENTS.md). Add an entry
when you burn time on retries, review rounds that don't converge, a dead end, or a brief that
came back off-target, and then find the way out (DECISIONS §6.9). When a lesson becomes a rule,
move the rule into DECISIONS or AGENTS.md and leave the entry here pointing to it.

Each entry: a short title, the issue or PR, what happened, what it cost, and the rule that
avoids it.

- **Test extension modules in isolation ([#180](https://github.com/yrashk/libycxx/issues/180)).**
  Importing `std` supplied placement allocation declarations that masked a GCC lookup failure
  when constructing a callable from `ycxx.extensions.functional` alone. Use a runtime test
  that imports only the leaf and constructs a target. The module keeps the allocation
  declarations reachable through non-exported using-declarations.
