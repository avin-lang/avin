---
title: Linux
summary: How Avin comes to build and run on x86_64 and aarch64 Linux - what in the toolchain assumes macOS, what it needs from Sysl, how Linux is built, tested and shipped, and the items that do it, in order.
weight: 43
---

Avin's targets are `aarch64-macos`, `x86_64-linux` and `aarch64-linux` (glibc), as
[decided](/spec/decisions/). This page is the plan for the two Linux targets: the places the
toolchain assumes macOS, what it needs from Sysl, how it is built, tested and shipped, and the items
that do the work, each one agent's. What a package says about machines is in
[packages](/spec/packages/#machines). Which items are done is in the [roadmap](/compiler/roadmap/)
and nowhere else.

## What assumes macOS

Most of the toolchain is already written for both systems: the runtime's Sysl gates its error
numbers, socket constants and `errno` location on `#if bsd`; its C keeps a Linux branch beside each
macOS one; the collector is precise and touches no system interface; the standard library reaches
the system only through Sysl bindings, and Sysl's library implements each for Linux (epoll for the
poller, `/proc` for process memory and children, glibc's numbers for signals). The table lists each
place that assumes macOS, and each Linux branch the items below have to prove on Linux.

| where | the assumption | on Linux |
|---|---|---|
| **Compiler: code and link** | | |
| `emit.sysl` module header; `codegen_units.sysl` (`compile_units`); `driver.sysl` (`link`) | The IR carries no `target triple` or `datalayout`; clang compiles it for its own default target | Right for a native build. A cross build passes `--target=<triple>` to every clang line |
| `driver.sysl` (`library_arguments`) | The link line is objects, the runtime or shims archive, the C unit, the libraries, `-lm`; ld64 resolves archives whatever their order | GNU ld reads an archive once, left to right, so the archives and libraries are one group (`-Wl,--start-group … --end-group`), which every ELF linker knows and which needs no lld installed. The linker names the archive members it took under `-t -t`, as ld64 does under `-t` |
| `driver.sysl` (`library_arguments`) | `-lm` is the only system library named | glibc 2.34 and later hold `pthread`, `dl` and `rt` in libc; `-pthread` is named on Linux for an older one |
| `driver.sysl` (`link`) | `-g` runs `dsymutil` to gather DWARF into `<exe>.dSYM` | Gated on `MacOS`. The ELF linker copies DWARF into the executable, so nothing replaces it; gdb and lldb read it in place |
| `driver.sysl` (`toolchain_in`, `clang_named`) | The tools are `clang`, `sysl` and `pkg-config` by those names | Distributions install `clang-18` and the like beside or instead of `clang`: `AVIN_CC` names it, and Sysl is told of it by `--cc` (`archive_command`) |
| `driver.sysl` (`missing_tool_on`) | A missing tool is answered with `brew install sysl-lang/tap/sysl` and `xcode-select --install` | Names Sysl's releases and the distribution's packages (`sudo apt install clang llvm pkg-config`) |
| `driver.sysl` (`archive_command`), which builds the runtime and the shims | `sysl build-c` is run with no `--target` | Right natively; a cross build passes it |
| `driver.sysl` (`runtime_key`, `entry_in`); `keys.sysl` | Nothing: every cache key and entry, and the archive a prefix ships, names its target | The same |
| `cunit.sysl` (`linked_flags`), `linker_search.sysl` | The system's own libraries, which stay dynamic, are the SDK's | glibc's alone. A distribution's `pkg-config` gives no `-L` for its own library directory, so the archive is looked for where the linker searches, which clang and GNU ld's script say; lld prints only what clang gives it |
| `linker_search.sysl` (`shared_stem`) | A shared library is `.dylib`, `.tbd` or `.so` | Also versioned names, `libssl.so.3` |
| `sysl_libraries.sysl` | `-lc` and `-lm` from a Sysl package's needs are dropped as always linked | The same on Linux; `-lpthread`, `-ldl` are harmless and kept |
| **Runtime** | | |
| `runtime/avin/rt/lookup.sysl` | Nothing: the lookup's pipe is closed on exec with `FD_CLOEXEC` (1) on both systems | The same |
| `__posix__/runner_watch.c` | The runner's exit is awaited on a kqueue; elsewhere it is asked about every tenth of a second | Linux's branch polls. `prctl(PR_SET_PDEATHSIG)` or a `pidfd` answers at once |
| `__posix__/stack_guard.c` | The stack's low end from `pthread_get_stackaddr_np` | The `pthread_getattr_np` branch |
| `__posix__/stack_guard.c` | An overflow arrives as `SIGSEGV` or `SIGBUS` | Linux raises `SIGSEGV`; both are caught |
| `cpu.sysl` | `struct timeval` read as `i64` then a low `i32` | Linux's `suseconds_t` is 64 bits; the low half is the count on a little-endian machine |
| `recovery.sysl` | `_setjmp`/`_longjmp` into 64 words | glibc has both; its `jmp_buf` is 25 words on x86_64 and 39 on aarch64, within 64 |
| `sockets.sysl`, `lookup.sysl`, `cpu.sysl`, `net.sysl`, `pipes.sysl` | Error numbers and `SOL_SOCKET`/`SO_ERROR` by `#if bsd` | Linux's numbers, in the `#else` branch |
| **Standard library** | | |
| `library/avin/process/process.avin` | `os()` is Sysl's `os()` | Answers `Linux`; the tests already branch on it |
| `library/avin/time/zone.avin` | The tz database at `TZDIR` or `/usr/share/zoneinfo`, the host's zone at `/etc/localtime` | The same paths; a minimal container has no tz database, so the Linux image installs `tzdata` |
| `library/avin/net/tls`, `library/avin/crypto` | OpenSSL found by `pkg-config` | `libssl-dev`, of OpenSSL 3.5 or newer for TLS, whose names Sysl's `openssl` package binds: Debian 13 has it, Ubuntu 24.04 (3.0) does not. The certificate store is the distribution's |
| `library/avin/signal/signal.avin` | Eight signals by number | The eight are the same numbers on Linux |
| **Tests** | | |
| `static_link_tests.sysl`, `sysl_libraries_tests.sysl`, `c_sources_tests.sysl`, `linked_twice_tests.sysl` | A shared library's ending, how it is made, and what lists the libraries a program loads | `make_shared`, `shared_ending` and `loaded_by` of `linker_search_tests.sysl` are of the system they run on: `.so`, `-shared`, `-Wl,-soname` and `readelf -d`. Frameworks and Mach-O files are tested on macOS only, run paths, versioned names and ELF files on Linux only |
| `debug_info_tests.sysl` | A `.dSYM` beside the executable | The DWARF sections are in the executable |
| `toolchain_tests.sysl` | `~/Library/Caches` | The XDG cache case |
| `tests/programs/run/c_void_pointer_libc.out` | `uname` answers `Darwin` | A per-system expected output |
| `tests/programs/run/c_rusage` | macOS's `proc_pid_rusage` | Read on macOS only: a `.macos.avin` file, or a case the corpus runs only on macOS |
| **Release** | | |
| `scripts/release.sh` | The asset is `avin-<v>-darwin-arm64.tar.gz` | One asset per target |
| `scripts/release.sh` | `otool -L` lists what the compiler links | `ldd` / `readelf -d` |
| `scripts/release.sh` | `shasum -a 256`, `stat -f %z` | `sha256sum`, `stat -c %s` |
| `scripts/release.sh` | "Apple's clang" on `/usr/bin` | The distribution's clang |
| `scripts/release.sh`; `packaging/homebrew/avin.rb` | The formula is `depends_on :macos` and `arch: :arm64`, over Sysl's macOS-only formula and `openssl@3` | `on_linux` with the two Linux tarballs, once Sysl's formula has them |

## What Avin needs from Sysl

An installed Avin runs Sysl at users' builds (`sysl build-c` for the runtime when no archive
shipped, and for every program's binding shims), so **Linux Avin needs Linux Sysl on every user's
machine**, not only at release. What it asks of Sysl:

1. **A Sysl for Linux to install.** Sysl releases carry `sysl-<v>-linux-x86_64.tar.gz` and
   `sysl-<v>-linux-arm64.tar.gz` in the macOS tarball's layout, for glibc 2.35 or newer and clang 16
   or newer. Avin builds with 0.27.0's.
2. **Sysl tested on Linux.** Avin needs Sysl's own gate green on both Linux targets each release,
   `sysl.fiber`, `sysl.io.poll` (epoll), `sysl.process` (`/proc`), `sysl.signal` and `sysl.threads`
   (futex) above all, since the runtime stands on them.
3. **Cross builds for Linux from macOS.** `sysl build --target x86_64-linux hello.sysl` on the Mac
   (Sysl 0.11.12, Apple clang 21) stops building the standard module: `stdio.h` not found. There is
   no way to name a Linux sysroot (the docs reach a sysroot only through the Android NDK's and
   wasi-sdk's clang). For `avin build --target`, a later item, Avin needs a sysroot named per target
   (a flag, a `targets.<t>` key or an environment variable) honoured by `build`, `build-c` and
   `build-lib` and by the link, which takes `-fuse-ld=lld`.
4. **Sysl's Homebrew formula on Linux** (`on_linux` with the two tarballs), for Avin's formula to
   depend on, once item 1 exists.

5. **The `openssl` package on OpenSSL 3.0.** It binds the constants of OpenSSL 3.5's QUIC callbacks
   without asking for the version, so a program with TLS does not build on Ubuntu 24.04, the CI's
   runner.
6. **Memory over glibc's allocator.** Building the compiler takes about 8 GB on Linux and 3 GB on
   macOS, or on Linux over jemalloc.
7. **`llvm-ar` beside a clang named by `--cc`.** Where a distribution has only `clang-18` and
   `llvm-ar-18`, `sysl build-c --cc clang-18` finds no `llvm-ar`.

Sysl's item 5 holds the TLS programs of Avin's item 10 below on Ubuntu 24.04's runners, its item 3
only item 12, cross builds, and its item 4 the formula of item 11.

## How Linux is built, tested and shipped

- **Built natively.** Avin is built on Linux by the Sysl on Linux, exactly as on the Mac; nothing is
  cross-compiled. An installed Avin needs Sysl and clang on the machine anyway, so a native build is
  the one users run.
- **Tested locally in a colima VM**, aarch64 Linux at native speed on Apple silicon, at most 4 CPUs
  and 6 GB: `scripts/linux/run.zsh <command>` runs a command over a copy of the worktree in the image
  `scripts/linux/Dockerfile` describes, as [releasing](/compiler/releasing/#linux-on-the-mac) gives
  it. Every such run goes through marshal as an external job of 6 GB with a deadline, since the work
  runs in the VM, which is up only while a command runs, and not in marshal's own processes.
- **Tested in CI** on GitHub's `ubuntu-24.04` (x86_64) and `ubuntu-24.04-arm` runners, on every push
  to `dev` and on every tag: install the Linux Sysl, build Avin, run the compiler's tests and the
  corpus. x86_64 is reached here and nowhere locally (an emulated x86_64 VM is too slow for a gate).
- **Shipped** as a tarball per target beside the macOS one, plus `install.sh`, which puts Avin and
  the Sysl it needs into a prefix (`~/.local` by default) and names the distribution's packages for
  what is missing. The Linux tarballs are built by the release workflow on the two native runners
  from the tag the release script made; the formula gains `on_linux` when Sysl's has it. No `.deb`.

## The items

Each is one agent's, in its own worktree, in this order; an item lists what it waits for. Items 1, 2,
3 and 9 need no Linux machine.

1. **`lookup-cloexec`**: the lookup's pipe set close-on-exec with `FD_CLOEXEC` (1). Test: a runtime
   test that reads `fcntl(F_GETFD)` of both ends while a lookup is held; and a run test that starts a
   child during a held lookup and finds only its three streams open (holds on Linux; on macOS it
   passes either way). Waits for nothing.
2. **`machine-conditions`**: the manifest's machines as [packages](/spec/packages/#machines) gives
   them: `package.targets`, the condition parser and its errors, `if` on dependencies, Sysl
   dependencies, C libraries and features, `install` by condition, `link-flags`, `--target` on
   `check`, and `avin tidy`/`avin vendor` over every target. Test: `package_tests` for every key,
   every error and every composition (`if` with `optional`, a dependency's conditional dependency, a
   feature that does not exist on the machine); `avin check --target x86_64-linux` on the Mac
   resolving the Linux set. Waits for nothing.
3. **`machine-files`**: `name.<symbol>.avin`, a module existing where any file is read, the import
   rule, `avin check` once per differing target, and the `avin.target` module (`os`, `arch`, `Arch`)
   as compile-time constants folded at `-O0` and `-O2`. Test: `tests/programs/run` and `reject` for
   each rule and diagnostic, checked for `x86_64-linux` and `aarch64-linux` from the Mac (checking
   builds nothing); an IR test that an untaken branch is absent at `-O0`. Waits for 2.
4. **`linux-image`**: `scripts/linux/Dockerfile` and `scripts/linux/run.zsh`, and the colima
   recipe in [releasing](/compiler/releasing/#linux-on-the-mac). Test: `sysl --version` and `sysl test` of a
   one-file Sysl program inside it, through marshal. Waits for Sysl's item 1.
5. **`linux-build`**: the compiler built on Linux, and its link made right there: grouped
   archives, `-pthread`, `AVIN_CC`, the Linux words for missing tools. Test: the compiler's
   unit tests (`sysl test compiler` without the corpus) green in the image; `toolchain_tests` for the
   new words and `AVIN_CC`. Waits for 4.
6. **`linux-runtime`**: the runtime's tests green on Linux: the stack guard, `getrusage`, the error
   numbers, the poller under the scheduler, signals, thread dumps; the runner watch made immediate
   with `PR_SET_PDEATHSIG`. Test: the runtime suite in the image; a run test that kills the runner
   and finds the program gone at once. Waits for 5.
7. **`linux-corpus`**: the execution corpus on Linux at `-O0` and `-O2` under GC stress: per-system
   expectations in the corpus driver (`NAME.linux.out` beside `NAME.out`), the macOS-only programs
   given machine files, every Linux difference found fixed. Test: the whole gate in the image, through
   marshal. Waits for 3 and 6.
8. **`linux-native-tests`**: the macOS-only cases given Linux twins: static linking (`.so`, `-shared`,
   `readelf -d`), and a library of the distribution's own packages, for which `pkg-config` names no
   directory, linked from its archive where `c-linking` has it `static`, while glibc's own never are;
   `-g` leaving its DWARF in the executable. Test: they are the tests; and a program with TLS and zlib,
   linked from their archives, for which `ldd` lists only glibc's, running in a Debian with no package
   installed. Waits for 5.
9. **`target-keys`**: the target in every cache key (runtime archive, shims, C unit, codegen units,
   the run cache) and a shipped archive under `share/avin/lib/<target>/`. Test: `toolchain_tests`
   that two targets never share an entry, and that an installed prefix finds its own target's
   archive. Waits for nothing.
10. **`linux-ci`**: `.github/workflows/linux.yml` on both runners. Test: the workflow green on a
    branch push. Waits for 7 and 8.
11. **`linux-release`**: `scripts/release.sh` per target with the portable commands above, the
    release workflow building the Linux tarballs from the tag and running step 6 of the release
    (verify from the tarball) on each runner, `install.sh`, and the formula's `on_linux`. Test: a
    dry release on a branch producing and verifying all three tarballs; `install.sh` into a fresh
    image. Waits for 9, 10 and Sysl's items 1 and 4.
12. **`cross-build`**: `avin build --target <t>` from the Mac, with a sysroot. Test: a hello and a
    program with bindings built for `x86_64-linux` on the Mac and run in the image. Waits for 9 and
    Sysl's item 3.
