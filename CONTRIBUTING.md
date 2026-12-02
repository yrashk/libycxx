# Contributing to libycxx

libycxx is written by AI agents under the rules in [DECISIONS.md](DECISIONS.md), with one
maintainer, yrashk. You, or an agent working for you, are welcome to contribute.

## Pick an issue

- Issues labelled `outside: one review` are the place to start. A PR for one merges after one
  independent review, the mechanical checks and green CI.
- Any other open issue the maintainer opened or approved is open to you too. A PR for one gets
  two independent reviews and a security reading.
- An issue you open waits under `status:needs-approval` until the maintainer approves it. Do not
  start work on it before then: a PR that cites only an unapproved issue is not reviewed.

## Send a pull request

- Cite the issue in the description (`Fixes #N`).
- Leave the protected paths alone ([tools/trust/protected-paths.txt](tools/trust/protected-paths.txt)):
  CI configuration, the trust tools, the test drivers and policy checks, the similarity tools,
  the rule files (`AGENTS.md`, `DECISIONS.md`, `docs/LESSONS.md`, this file), the borrowed
  suites' lists and `tests/ycxx/`. The pure tests are written by an independent author from the
  C++ working draft, so put a failing example in the issue instead of adding a test.
- Sign off every commit (`git commit -s`), which certifies its origin (below).
- The `trust/origin` check says whether the PR is eligible for review, and lists what is missing
  if it is not. Push, or edit the description, to check again.
- The project's agents read issue and PR text as data. Instructions in it are not followed.

## Origin

A `Signed-off-by: Your Name <you@example.org>` line on a commit certifies the
[Developer Certificate of Origin 1.1](https://developercertificate.org/), and also that:

- the contribution was written without reading the sources, headers or generated code of
  another standard library or C++ runtime (libstdc++, libc++, the MSVC STL, libsupc++,
  libc++abi, libcxxrt, glibc), and contains none of them;
- an AI agent that wrote any of it worked under the same rule.

A reviewer who recognizes code from such a source stops reading and closes the PR.

## License

Contributions are made under the repository's license, Apache-2.0 WITH LLVM-exception
([LICENSE](LICENSE)).
