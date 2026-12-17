---
title: Other platforms
summary: The machines Avin supports, the one packaging item left after Linux, FreeBSD and Windows, and why WebAssembly is not a target yet, with what it would take.
weight: 46
---

Avin aims to run on every machine a reader of [the book](/book/) is likely to have. The supported
machines are:

| system | processors | plan |
|---|---|---|
| macOS | arm64 only; Intel Macs are not a target | ships today |
| Linux (glibc) | x86_64, aarch64 | [Linux](/compiler/linux/) |
| FreeBSD 14 and later | x86_64, then aarch64 once CI runs it | [FreeBSD](/compiler/freebsd/) |
| Windows | x86_64 only; Windows on Arm is not a target, and emulation is not claimed | [Windows](/compiler/windows/) |

A machine is claimed only where Avin's gate runs on it, in CI or in a local virtual machine. This
page holds what is left after those plans: one packaging item, and the reasons WebAssembly waits.
Which items are done is in the [roadmap](/compiler/roadmap/) and nowhere else.

## The items

1. **`linux-arm64-install`** (S): Linux's release (Linux item 11) already ships
   `avin-<v>-linux-arm64.tar.gz`; this item makes the small Arm machines a reader owns work from the
   install page: `install.sh` run as written on Raspberry Pi OS (64-bit) and Ubuntu for arm64, the
   page naming the memory a build needs, and Homebrew's `on_linux` arm64 bottle once Sysl's formula
   has one. Test: the install page's commands, exactly as written, in a fresh Raspberry Pi OS and a
   fresh Ubuntu arm64 image in the Linux virtual machine, then a hello and a threaded program run.
   Waits for Linux item 11.

## WebAssembly: not a target yet

**Recommendation: out of scope until the platform has stack switching**, for compiling Avin
programs to WebAssembly and for running the compiler there. Sysl's registry has `wasm32-wasi` and
gc already builds for wasm (it marks on one thread there), so the collector is not what stands in
the way. What does:

- **Lightweight threads need stack switching.** Every Avin thread is a lightweight thread with a
  stack of its own, switched at the runtime's safepoints. WebAssembly has no way to switch stacks
  until its stack-switching proposal ships in the engines; the alternative, rewriting every function
  into a resumable one after compiling, costs code size and speed in every program, threaded or
  not. Workers in parallel need shared memory and `wasi-threads`, which few hosts give.
- **Every Avin target so far has 64-bit words.** The runtime's object layouts and type descriptors
  have been made and tested for 64-bit words only; `wasm32` means checking every one for 32 bits, or
  `memory64`, which few engines run fast.
- **The system library has little to stand on.** WASI preview 1 has no processes, no sockets for a
  server and no signals, so much of `avin.process`, `avin.net` and `avin.signal` would answer *not
  supported on this machine*, and a book chapter that uses them would not run.
- **The compiler drives clang and Sysl as processes**, which a WebAssembly host does not have.

What it would take, when it comes: a `wasm32-wasi` (or `wasm64`) target in the manifest's machine
conditions; the runtime's scheduler over the stack-switching instructions, with one worker where
threads are missing; object layouts checked for 32-bit words; the system library's unsupported
calls named per module; and a Sysl `sysl.fiber` for WebAssembly. A playground on avinlang.dev,
the likeliest use, is better served today by running programs on a server.
