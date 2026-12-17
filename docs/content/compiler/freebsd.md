---
title: FreeBSD
summary: How Avin comes to build and run on FreeBSD - what it shares with macOS and with Linux, what it needs from Sysl and gc, how it is built, tested and shipped, and the items that do it, in order.
weight: 44
---

Avin's FreeBSD targets are `x86_64-freebsd` (amd64), first, and `aarch64-freebsd`, on FreeBSD 14
and later. This page is the plan for them: what FreeBSD shares with the systems Avin already runs
on, what it needs from Sysl and gc, how it is built, tested and shipped, and the items that do the
work, each one agent's. Which items are done is in the [roadmap](/compiler/roadmap/) and nowhere
else.

## Why it comes before Windows

FreeBSD is a small stage made of pieces Avin already has, and Windows a large one made of new
pieces, so FreeBSD goes first, straight after [Linux](/compiler/linux/):

- **From macOS it takes the C library and the poller.** FreeBSD's libc is a BSD one, so the error
  numbers, socket constants and `errno` location the runtime gates on `#if bsd` are already the
  right ones in nearly every case, and kqueue is the poller on both, so `sysl.io.poll` and the
  runtime's kqueue branches serve it as written.
- **From Linux it takes everything about the executable.** ELF objects, `lld` (FreeBSD's own system
  linker), DWARF in the executable, `.so` names, the target in cache keys, a tarball per target
  and `install.sh`: all made for Linux, all reused.
- **Its system compiler is clang**, in the base system, so the toolchain is there before anything
  is installed.

Its eight items are small or medium; [Windows](/compiler/windows/)' eighteen include five large
ones and a second hosted library in Sysl. Doing FreeBSD first adds a fourth system in a few weeks
while Linux's per-target work is fresh, and it holds Windows back by little: Windows waits on
Sysl's much larger port either way.

## What differs from macOS and Linux

| where | macOS or Linux | on FreeBSD |
|---|---|---|
| Sysl's `bsd` | Holds on macOS only | Holds on FreeBSD too; each constant under it checked against FreeBSD's headers, since a few differ from macOS's (`ECANCELED`, some `O_` flags) |
| `__posix__/runner_watch.c:28,63` | kqueue under `__APPLE__` | kqueue under `__APPLE__` or `__FreeBSD__`: the child learns at once |
| `__posix__/stack_guard.c:91` | `pthread_get_stackaddr_np`, or `pthread_getattr_np` | `pthread_attr_get_np` and `pthread_attr_getstack` |
| `__posix__/stack_release.c:37`, `heap_release.c:35` | `__APPLE__` branches for giving pages back | `MADV_FREE`, as on macOS |
| `cpu.sysl` | `struct timeval` read as described for Linux | `suseconds_t` is a `long`, as on Linux |
| process memory and children | `proc_pid_rusage` on macOS, `/proc` on Linux | `sysctl` (`kern.proc.pid`, `hw.physmem`): FreeBSD mounts no `/proc` by default |
| the futex wait | `__ulock_wait` on macOS, `futex` on Linux | `_umtx_op` |
| `driver.sysl` link line | ld64; GNU ld or `lld` | `lld` is the system linker; `-pthread`; `libdl`'s calls are in libc |
| missing tools | Homebrew and Xcode words; the distribution's packages | `pkg install llvm pkgconf openssl` |
| `library/avin/time/zone.avin` | `/usr/share/zoneinfo`, `/etc/localtime` | The same paths |
| `library/avin/net/tls` | OpenSSL by `pkg-config` | The `openssl` package's, which ships `.pc` files; the base system's has none |
| `tests/programs/run/c_void_pointer_libc.out` | `uname` answers `Darwin` or `Linux` | `FreeBSD`: a third expectation |

## What Avin needs from Sysl and gc

1. **FreeBSD in Sysl's target registry**: `x86_64-freebsd` (`x86_64-unknown-freebsd14`) and
   `aarch64-freebsd` (`aarch64-unknown-freebsd14`), with `freebsd` in `#if`'s vocabulary and `posix`
   and `bsd` holding there.
2. **The hosted library on FreeBSD**: the constants under `#if bsd` checked against FreeBSD's
   headers; `sysl.threads`' futex wait over `_umtx_op`; `sysl.process`' memory, usage and children
   over `sysctl`; `sysl.fiber`'s stacks and switch (POSIX calls and the same two processors, so a
   check more than a port); `sysl.io.poll` over kqueue, as on macOS.
3. **A Sysl for FreeBSD to install**: release tarballs `sysl-<v>-freebsd-x86_64.tar.gz` and, with
   item 4 green there, `sysl-<v>-freebsd-arm64.tar.gz`, in the macOS tarball's layout.
4. **Sysl tested on FreeBSD**: Sysl's gate green on amd64 in a CI virtual machine every release.
5. **gc's suite green on FreeBSD.** gc asks the system for nothing, and its parallel marking is
   compiled for both processors already, so this is a check, not a port.

## How FreeBSD is built, tested and shipped

- **Built natively** in FreeBSD by the FreeBSD Sysl, as everywhere else.
- **Developed in a local virtual machine**: FreeBSD for aarch64 under QEMU with Apple's hypervisor
  runs at native speed on the Mac; `scripts/freebsd/` holds the recipe and a `run.zsh` like
  Linux's. Every run goes through marshal as `marshal submit --external` with a memory figure and a
  deadline.
- **Tested in CI** in a FreeBSD virtual machine on GitHub's Linux runners (GitHub has no FreeBSD
  runner), with `vmactions/freebsd-vm` for amd64 on every push to `dev` and every tag. aarch64 is
  claimed and released once `cross-platform-actions/action`'s arm64 FreeBSD machine runs the gate
  within the job's time limit; until then it is tested in the local machine and not released.
- **Shipped** as a tarball per target, `avin-<v>-freebsd-x86_64.tar.gz` (and `-arm64`), with
  `install.sh` taught FreeBSD's package names. A FreeBSD port can follow.

## The items

Each is one agent's, in its own worktree, in this order; an item lists what it waits for and its
rough size (**S** an afternoon's agent, **M** a day's). Item 1 needs no FreeBSD machine.

1. **`freebsd-target`** (S): `freebsd` in the manifest's [machine conditions](/spec/packages/#machines)
   (`posix` holding there), the two targets among `package.targets`, `name.freebsd.avin` files,
   `avin.target`'s `os` answering `FreeBSD`. Test: `package_tests`; `run` and `reject` cases checked
   for `x86_64-freebsd` from the Mac. Waits for Linux items 2, 3 and 9.
2. **`freebsd-vm`** (S): `scripts/freebsd/` (the image with clang, lld, pkgconf, openssl, git, zsh
   and the FreeBSD Sysl) and `run.zsh`, and its recipe in [releasing](/compiler/releasing/). Test:
   `sysl --version` and `sysl test` of a one-file program in it, through marshal. Waits for Sysl's
   items 1 and 3.
3. **`freebsd-build`** (S): the compiler built in FreeBSD, the link line and missing-tool words for
   it. Test: the compiler's unit tests in the machine; `toolchain_tests` for the words. Waits for 2.
4. **`freebsd-runtime`** (M): the runtime's tests green: the kqueue runner watch, the stack bounds,
   the constants, memory and usage, the poller under the scheduler, signals, thread dumps. Test: the
   runtime suite in the machine; a run test that kills the runner and finds the program gone at once.
   Waits for 3 and Sysl's item 2.
5. **`freebsd-corpus`** (M): the corpus at `-O0` and `-O2` under GC stress, `NAME.freebsd.out` where
   output differs, every difference fixed. Test: the whole gate in the machine. Waits for 1 and 4.
6. **`freebsd-native-tests`** (S): Linux's twins of the macOS-only cases (static linking with `.so`
   and `readelf -d`, DWARF in the executable, the XDG cache) run on FreeBSD. Test: they are the
   tests. Waits for 3.
7. **`freebsd-ci`** (S): `.github/workflows/freebsd.yml` in `vmactions/freebsd-vm` (amd64), and the
   arm64 job if it fits its time limit. Test: the workflow green on a branch push. Waits for 5 and 6.
8. **`freebsd-release`** (S): the tarballs built and verified by the release workflow in the CI
   machine, `install.sh` on FreeBSD, and the FreeBSD section of
   [getting started](/getting-started/). Test: a dry release on a branch; `install.sh` and every
   command on the install page, exactly as written, in a fresh machine. Waits for 7 and Sysl's
   item 3.
