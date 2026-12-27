---
title: Windows
summary: How Avin comes to build and run on x86_64 Windows - the toolchain and its ABI, what in the toolchain assumes a POSIX system, what it needs from Sysl and gc, how Windows is built, tested and shipped, and the items that do it, in order.
weight: 45
---

Avin's Windows target is `x86_64-windows`, Sysl's registry name for the triple
`x86_64-pc-windows-msvc`: the Microsoft C ABI, linked by `lld-link` against the Universal C Runtime
and the Windows SDK, as [proposed](/spec/decisions/#proposed). Windows means x86_64 only: Windows on
Arm is not a target, and an x86_64 Avin running there under emulation is neither claimed nor
supported. This page is the plan: the toolchain, the places Avin assumes a POSIX system, what it
needs from Sysl and gc, how it is built, tested and shipped, and the items that do the work, each
one agent's. The goal is that a reader on a Windows PC installs Avin and runs every program in
[the book](/book/). Which items are done is in the [roadmap](/compiler/roadmap/) and nowhere else.

The work follows [Linux](/compiler/linux/) and [FreeBSD](/compiler/freebsd/): Linux makes the
toolchain name its target everywhere (cache keys, archives, expectations, machine files), and
Windows builds on that.

## The toolchain

- **The compiler is clang** from the LLVM release for Windows, targeting `x86_64-pc-windows-msvc`;
  the linker is `lld-link`, reached as `clang -fuse-ld=lld`. Archives are `.lib`, made by
  `llvm-lib`; executables end in `.exe`.
- **The C runtime and system libraries are Microsoft's**: the Universal C Runtime, the MSVC
  start-up libraries and the Windows SDK's import libraries (`kernel32`, `ws2_32`, `bcrypt`,
  `ntdll`), installed with the Visual Studio Build Tools' C++ workload. clang finds them itself.
- **Debug information is CodeView**: `-g` compiles with `-gcodeview` and links with `/DEBUG`,
  writing `<exe>.pdb` beside the executable; lldb, WinDbg and Visual Studio read it.
- **Text is UTF-8 inside, UTF-16 at the system's edge.** Avin's `string` stays UTF-8; every call
  that takes or answers a name (files, environment, arguments, processes, the console) goes through
  the `W` interface with a conversion at the boundary, never the code-page (`A`) one.

## What assumes a POSIX system

The runtime keeps its system code under `__posix__`, and every one of its C files is there; the
standard library reaches the system only through Sysl bindings. So most of the work is Sysl's (the
next section), and Avin's own share is the list below.

| where | the assumption | on Windows |
|---|---|---|
| **Compiler: code and link** | | |
| `driver.sysl:76` | The tools are `clang`, `sysl`, `pkg-config` | `clang.exe`, `sysl.exe`; `pkg-config` is `pkgconf`, shipped in the zip for the libraries the zip carries |
| `driver.sysl:973` (`runtime_archive_name`) | The runtime archive is `libavinrt-<target>-<key>.a` | `.lib` on Windows |
| `driver.sysl:1035` | The link line names `-lm` and writes `-o <exe>` | No `-lm` (the C runtime holds it); the output gains `.exe`; `-fuse-ld=lld`, `/subsystem:console` |
| `driver.sysl:1050` | `-g` runs `dsymutil` | CodeView and a `.pdb`, nothing to gather |
| `driver.sysl:128-129,841,1050` | A missing tool is answered with Homebrew and Xcode words | The `winget` and `scoop` commands for LLVM, the Build Tools and Sysl |
| `cunit.sysl`, `shim.sysl` | A C library is `-l<name>` found by `pkg-config`, or a `.dylib`/`.so` | An import or static `<name>.lib`, and its DLL beside the executable at run time |
| `cache.sysl:104` | Paths are joined with `/` | Windows accepts `/`; a deep cache path passes 260 characters, so long paths are written with the `\\?\` prefix |
| **Runtime** | | |
| `__posix__/stack_guard.c` | A thread's stack overflow arrives as `SIGSEGV` on an alternate signal stack | A vectored exception handler for `EXCEPTION_STACK_OVERFLOW`, with `SetThreadStackGuarantee` for room to report it |
| `__posix__/stack_release.c`, `heap_release.c` | Pages given back with `madvise` | `VirtualFree(MEM_DECOMMIT)` or `DiscardVirtualMemory` |
| `__posix__/thread_dump.c` | The dump is asked for by the quit signal | Ctrl-Break, the console's quit |
| `__posix__/runner_watch.c` | A child sees its runner end by kqueue or by polling | A job object with `KILL_ON_JOB_CLOSE` ends every child with the runner, at once |
| `__posix__/child_pipes.c`, `stdio_bytes.c`, `socket_peek.c`, `secret_tty.c`, `file_identity.c` | Descriptors, `termios`, `st_dev`/`st_ino` | Handles, the console mode, the volume serial number and file index |
| `scheduler.sysl`, `select.sysl`, `sockets.sysl`, `pipes.sysl`, `input.sysl` | Waits go through `sysl.io.poll`'s kqueue or epoll | The same calls over Sysl's completion-port set (Sysl's item 2) |
| `cpu.sysl`, `lookup.sysl` | `getrusage`; the lookup's pipe | `GetProcessTimes`; the lookup's wake through the port |
| **Standard library** | | |
| `library/avin/fs/path.avin:101,153,402` | One root, `/`; one separator | Drive letters, UNC paths, both separators read, `\` written |
| `library/avin/fs/lock.avin`, `mapped.avin`, `watch.avin` | `flock`, `mmap`, kqueue and inotify | `LockFileEx`, file mappings, `ReadDirectoryChangesW` |
| `library/avin/process/process.avin` | `posix_spawn`, an argument vector, signals end a child | One command line, quoted; exit codes only; `TerminateProcess` |
| `library/avin/signal/signal.avin` | Eight signals by number | Console control events (below) |
| `library/avin/time/zone.avin` | The tz database at `/usr/share/zoneinfo`, the host's zone at `/etc/localtime` | A tz database shipped with Avin; the host's zone from the system's zone name |
| `library/avin/net/tls`, `library/avin/crypto` | OpenSSL by `pkg-config`, the system's certificate files | OpenSSL shipped in the zip; certificates from the Windows store |
| **Editors** | | |
| `lsp.sysl:1456-1479` | A file URI is `file://` and a path | `file:///C:/…` and `file:///c%3A/…` both read; the drive letter's case kept |
| `avin-intellij` `ServerCommand.kt:58-71`; `editors/vscode/src/server.ts:45-58` | `avin` found on `PATH` by that name | Each `PATHEXT` suffix tried (`avin.exe`); `Path` read whatever its case |
| **Tests** | | |
| `runner.sysl:88`, `corpus_tests.sysl` | Expectations split on `\n` | A checkout may turn `\n` into `\r\n`: `.gitattributes` pins `eol=lf`, and the runner reads a `\r\n` expectation as `\n` |

The text grammars (TextMate, the IntelliJ lexer) already read `\r\n` and need nothing; the editors'
other needs are item 15.

### Decisions this plan makes

- **Output is never translated.** Avin writes exactly the bytes a program writes: `println` ends a
  line with `\n` on Windows too, and the runtime puts the standard streams in binary mode. Reading
  already takes `\r\n` as one line end (`library/avin/io/io.avin:127`).
- **Signals are console control events.** Ctrl-C is the interrupt signal; Ctrl-Break is quit (and
  writes the thread dump); closing the console window is hangup; logging off and shutting down are
  terminate. A program watches them through `avin.signal` as on any system. Sending interrupt to a
  child sends Ctrl-Break to the child's own process group, which the process API gives every child;
  terminate is `TerminateProcess`. The other signals answer *not supported on this machine*.
- **A child's end is an exit code.** Windows has no death by signal: a child ended by
  `TerminateProcess` reports the code it was given, and one that crashed reports its exception code
  (`0xC0000005`), which the process API names as the crash it is.
- **Paths are written the machine's way and read either way.** `avin.fs.path` reads `/` and `\`,
  writes `\`, and knows `C:\`, `\\server\share\` and `\\?\`; a path is still a `string`.

## What Avin needs from Sysl and gc

An installed Avin runs Sysl at users' builds, so **Windows Avin needs Windows Sysl on every user's
machine**. Sysl's registry has `x86_64-windows`, and its C ABI work is measured against Microsoft's
compiler; its hosted library is POSIX throughout (`__posix__` directories only), and it ships no
Windows build. What Avin needs:

1. **A Sysl for Windows to install**: a release zip `sysl-<v>-windows-x86_64.zip` in the macOS
   tarball's layout, and a `scoop` manifest and a `winget` package for Avin's to depend on.
2. **The hosted library on `x86_64-windows`**: the modules Avin's runtime and bindings import,
   behind the APIs they have today, over the `W` interface:
   - `sysl.fiber`: stacks reserved with `VirtualAlloc` and committed as they are touched, a guard
     page, `Stack.low()`, pages given back; the switch saving Windows' callee-saved registers
     (`rdi`, `rsi`, `xmm6`–`xmm15`) and the thread block's stack bounds (`StackBase`, `StackLimit`,
     `DeallocationStack`), without which the system's own stack checks fail on a fiber's stack.
   - `sysl.threads`, `sysl.sync`: threads, slim reader/writer locks and condition variables, the
     futex wait as `WaitOnAddress`, `yield_now`.
   - `sysl.io.poll`: the set over an I/O completion port with readiness semantics, so its users
     need no change: sockets through the AFD poll request, pipes through a zero-byte overlapped
     read, the wake through `PostQueuedCompletionStatus`, a handle's signal (a child's end) through
     a registered wait.
   - `sysl.io.wait`, `sysl.io`'s hosted streams: one handle type for files, pipes, sockets and the
     console, where POSIX has `int` descriptors. **This is Sysl's design question**; Avin needs only
     that every module agree on it.
   - `sysl.fs`: files and metadata, `rename` over a file another process has open (POSIX rename
     semantics), removal of an open file, symbolic links and junctions, long paths, errors mapped
     from `GetLastError` to the same kinds, `cache_dir`/`config_dir`/`data_dir` as already
     documented, locks, mappings.
   - `sysl.path` (and `sysl.fs.walk`'s globs): Windows paths, drive letters, UNC, both separators.
     Its docs call it POSIX by design; Windows needs that decision revisited.
   - `sysl.process`: `CreateProcessW` with each argument quoted as `CommandLineToArgvW` reads it,
     `.bat` and `.cmd` either quoted for `cmd.exe` or refused, the `PATHEXT` search, the environment
     block, exit codes, `wait_pid`/`try_wait_pid`, `kill`, a process group per child, `exec` as
     start, wait and exit, `total_memory` and `resident_bytes`, and usage from `GetProcessTimes`.
   - `sysl.signal`: the console control events as the signals named above.
   - `sysl.net`: Winsock started once, sockets as handles, `WSA` errors mapped to the same kinds,
     non-blocking sockets, `AF_UNIX`, `IPV6_V6ONLY` set explicitly (its default differs).
   - `sysl.time`: the monotonic clock from the performance counter, wall time from
     `GetSystemTimePreciseAsFileTime`, high-resolution waitable timers.
   - `sysl.env` (names compared without case), `sysl.args` (`GetCommandLineW`, UTF-8 arguments),
     `sysl.tty` (console mode for hidden input, virtual-terminal sequences for color, window size),
     and a seed from `ProcessPrng` where POSIX has `sysl.posix.rand.seed_from_os`.
   - `sysl.posix.time.zoneinfo_root` has no meaning on Windows: Avin ships its own tz database and
     needs only that the module's absence there is a machine file away, not a failed build.
3. **Sysl's toolchain on Windows**: `sysl build`, `build-c`, `build-lib` and `test` running on
   Windows with clang for `x86_64-pc-windows-msvc`, `lld-link`, `.lib` archives and `.exe`
   outputs, CodeView for `-g`, `--cc` honoured, and a package's C libraries named as `.lib` files.
4. **Sysl tested on Windows**: Sysl's own gate green on `x86_64-windows` on GitHub's
   `windows-2025` runner every release, the modules in item 2 above all.
5. **gc's suite green on `x86_64-windows`**, built by clang for the Microsoft ABI, its parallel
   marking included. gc asks the system for nothing (its `requires {}` is empty, and the page
   release is Avin's hook), so this is a check, not a port.

Sysl's items 1, 3 and 4 hold Avin's item 4 and everything after it; Sysl's item 2 holds items 6 to
11, each on the modules it names.

## How Windows is built, tested and shipped

- **Built natively** on Windows by the Windows Sysl, as on the Mac and Linux.
- **Tested in CI**, and only there: GitHub's `windows-2025` runner (x86_64) installs LLVM and the
  Windows Sysl (the Build Tools' C++ workload is on the runner), builds Avin, and runs the
  compiler's tests and the corpus at `-O0` and `-O2`, on every push to `dev` and on every tag. No
  Windows machine is at hand, so a failure is chased with a branch push and the runner's logs, and
  a test that needs a session gets a workflow of its own that uploads what it saw.
- **Shipped** as `avin-<v>-windows-x86_64.zip` (`bin\avin.exe`, `share\avin`, the runtime's `.lib`
  archives, OpenSSL's DLLs and import libraries, `pkgconf`, the tz database), built by the release
  workflow on the Windows runner from the tag, plus a `scoop` manifest in an
  `avin-lang/scoop-bucket` repository and a `winget` manifest submitted to the community
  repository. Both depend on LLVM and on Sysl's package; the Build Tools are named on the install
  page, since neither installer chooses a Visual Studio workload well.

## The items

Each is one agent's, in its own worktree, in this order; an item lists what it waits for and its
rough size (**S** an afternoon's agent, **M** a day's, **L** several). Items 1 to 3 and 15 need no
Windows machine.

1. **`windows-target`** (S): `windows` in the manifest's closed set of
   [machine conditions](/spec/packages/#machines) (`posix` false there), `x86_64-windows` among
   `package.targets`, `name.windows.avin` files, `avin.target`'s `os` answering `Windows`. Test:
   `package_tests` for each key and error; `tests/programs/run` and `reject` checked for
   `x86_64-windows` from the Mac; `avin check --target x86_64-windows`. Waits for Linux items 2, 3
   and 9.
2. **`windows-link-line`** (M): the compiler's link and archive steps per target: `.exe`, `.lib`,
   `lld-link`'s flags, no `-lm`, CodeView and `/DEBUG` for `-g`, C libraries as `.lib`, the
   missing-tool words for Windows. Test: `toolchain_tests` asserting the `x86_64-windows` command
   lines, built on the Mac. Waits for nothing.
3. **`line-endings`** (S): `.gitattributes` with `eol=lf` over the corpus and every expectation;
   the runner and the corpus driver reading a `\r\n` expectation as `\n`; the standard streams in
   binary mode. Test: runner tests with a CRLF expectation file passing, and a program whose output
   holds a `\r` keeping it. Waits for nothing.
4. **`windows-bootstrap`** (S): a workflow on `windows-2025` that installs LLVM and the Windows
   Sysl, builds the compiler and runs `avin --version` and a hello. Test: the workflow green on a
   branch push. Waits for Sysl's items 1 and 3.
5. **`windows-build`** (M): the compiler built and linking programs on Windows: `avin build`, `avin
   run`, the run cache under `%LOCALAPPDATA%\avin`, long cache paths. Test: the compiler's unit
   tests (without the corpus) green on the runner; a cache test past 260 characters. Waits for 2
   and 4.
6. **`windows-fibers`** (L): the runtime's lightweight threads on Windows: the scheduler on Sysl's
   Windows fibers, the stack guard as a vectored exception handler, stacks and heap pages given
   back, time-slicing at safepoints, the thread dump on Ctrl-Break. Test: the runtime's scheduler,
   threads, overflow and stack-release tests on the runner; a hundred thousand threads started and
   joined; an overflow in a lightweight thread reported with its trace. Waits for 5 and Sysl's
   `sysl.fiber`, `sysl.threads` and `sysl.sync`.
7. **`windows-poller`** (L): every wait through the completion-port set: sockets, pipes, a child's
   end, the console's input on a helper thread posting to the port, `select`, wakes between workers.
   Test: the runtime's sockets, pipes, select and input tests on the runner; ten thousand threads
   each parked on its own socket, woken in turn. Waits for 6 and Sysl's `sysl.io.poll`.
8. **`windows-time`** (M): clocks, timers and zones: deadlines never early, and late by at most the
   measured timer resolution; the tz database shipped in `share\avin\zoneinfo`; Windows zone names
   mapped to IANA names by a table generated from CLDR's `windowsZones` (a `scripts/` generator
   beside the Unicode tables); the host's zone from `GetDynamicTimeZoneInformation`; `TZ` honoured.
   Test: `zone_tests`, `timers_tests` and `time_tests` on the runner; the table checked against a
   CLDR sample. Waits for 7 and Sysl's `sysl.time`.
9. **`windows-fs`** (L): `avin.fs` and `avin.fs.path` on Windows: every path form above, joining and
   splitting, globs over both separators, metadata (the read-only attribute, no execute bit),
   replacing and removing open files, links and junctions, locks, mapped files, watching. Test: the
   path tests for every Windows form, run on every machine (parsing a path asks nothing of the
   system); the fs, lock, mapping and watch tests on the runner. Waits for 5 and Sysl's `sysl.fs`
   and `sysl.path`.
10. **`windows-process`** (L): starting children (arguments with spaces, quotes and trailing
    backslashes; a `.cmd`), the `PATHEXT` search, the environment without case, exit codes and
    crashes, `kill`, the console control events in `avin.signal`, children ended with the runner,
    hidden input and color at the console. Test: the process and signal tests on the runner, an
    argument round trip over every awkward character, and a child's crash reported as one.
    `process.findProgram` answers what the start runs, by one search the two share: a name holding
    `\`, `/` or a drive is a path; any other is looked for in the program's own directory, the current
    one (unless `NoDefaultCurrentDirectoryInExePath` is set), the system's, Windows' and then those of
    `Path`; in each, a name that ends in one of `PATHEXT`'s suffixes as it is, and any other with each
    suffix in turn, all compared without case. Test: `process_find_program` with those forms. Waits for
    7 and Sysl's `sysl.process`, `sysl.signal`, `sysl.env`, `sysl.args` and `sysl.tty`.
11. **`windows-net`** (M): sockets (TCP, UDP, `AF_UNIX`, dual-stack IPv6), name lookup, and TLS over
    the zip's OpenSSL with the trusted certificates read from the Windows store. Test: the net and
    TLS tests on the runner; a certificate added to the user's store with `certutil -user` and a
    handshake that trusts it. Waits for 7 and Sysl's `sysl.net`.
12. **`windows-c-bindings`** (M): `@c` bindings on Windows: the C unit compiled for the Microsoft
    ABI, libraries as `.lib` with their DLLs copied beside the executable, `c-libraries` with a
    Windows block in the manifest; SQLite and the stressors (`avin-lang/cairo`, `freetype`) built
    on the runner. Test: the C bindings corpus and `avin.sqlite`'s tests on the runner. Waits for 5.
13. **`windows-corpus`** (L): the execution corpus on Windows at `-O0` and `-O2` under GC stress:
    `NAME.windows.out` where output differs, POSIX-only programs given machine files, every
    difference found fixed. Test: the whole gate on the runner. Waits for 6 to 12.
14. **`windows-native-tests`** (M): the macOS-only cases given Windows twins: static linking
    (`.lib`, `llvm-readobj --coff-imports`), `-g` (a `.pdb`, and an lldb backtrace naming the Avin
    source), the cache and configuration directories. Test: they are the tests. Waits for 5.
15. **`windows-editors`** (S): `avin lsp` reading and writing Windows file URIs; the IntelliJ plugin
    and the VS Code extension finding `avin.exe` through `PATHEXT` and `Path`. Test: LSP tests with
    Windows URIs, run on every machine; the plugin's `ServerCommand` tests and the extension's
    server tests with a Windows-shaped environment. Waits for nothing.
16. **`windows-ci`** (S): `.github/workflows/windows.yml`, the full gate on every push to `dev` and
    every tag. Test: the workflow green on a branch push. Waits for 13 and 14.
17. **`windows-release`** (M): `scripts/release.sh` and the release workflow making and verifying
    the zip, the `scoop` bucket and the `winget` manifest. Test: a dry release on a branch; on a
    fresh runner, `scoop install` from the branch's manifest, then a hello, a TLS client and a
    threaded server run from the installed Avin. Waits for 16 and Sysl's `scoop` and `winget`
    packages.
18. **`windows-install-docs`** (S): the Windows section of [getting started](/getting-started/):
    the Build Tools' C++ workload, `scoop` and `winget`, where Avin keeps its cache and settings,
    and the book's examples that name a POSIX command given their Windows form. Test: a CI job that
    runs every command on the page, exactly as written, on a fresh `windows-2025` runner. Waits for
    17.
