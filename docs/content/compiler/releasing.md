---
title: Releasing
summary: How a release of the compiler is cut, what its tarball holds, and what is left to publish it.
weight: 42
---

A release is cut on the Mac that builds it, by one script that publishes nothing:

```sh
scripts/release.sh 0.0.1
```

It refuses unless the tree is clean and `HEAD` is `origin/dev` (`--expect <sha>` names another
commit, which is how a branch is put through a dry run, and `--repo <dir>` another checkout). Then,
each step timed into `release-out/<version>/release.log` with its output beside it:

1. **The version.** It stamps `const Version` in `compiler/dev/avinlang/compiler/cli.sysl` and
   `package.version` in `compiler/sysl.hocon`, which a test holds in step, and in
   `library/library.hocon`, which the compiler checks against its own version and refuses a library
   that differs from, and commits the stamp as
   `avin <version>` on the local branch, unless the tree carries that version already.
2. **The compiler**, built at `-O2` by the `sysl` on `PATH`.
3. **The prefix.** `bin/avin`; `share/avin/library` and `share/avin/runtime` as git tracks them;
   `share/avin/editors`, the TextMate grammars of `.avin` and `.lavin` and the VS Code extension
   `avin-<version>.vsix` (packaged from the released commit, in a scratch directory; a failed
   packaging fails the release; install it with
   `code --install-extension $(brew --prefix)/share/avin/editors/avin-<version>.vsix`); and
   `share/avin/lib/<target>/libavinrt-<target>-<key>.a`, the runtime's archive for the machine the
   release is built on. The archive is built by the staged compiler from the staged runtime, and
   shipped without the key of the Sysl and the clang that its name in the cache ends with, so its
   key, a hash of the compiler's version, the target and the runtime's sources, is the one an
   installed compiler computes, and an installed compiler links it without
   running Sysl.
4. **The tarball**, `avin-<version>-darwin-arm64.tar.gz`, and its sha256.
5. **The proof, from the tarball.** It unpacks the tarball outside the repository, makes the prefix
   read-only as a Homebrew keg is, and from a scratch directory, with `AVIN_ROOT` unset and a fresh
   `AVIN_CACHE`, runs `avin --version`; builds and runs a hello program with only `/usr/bin` and
   `/bin` on `PATH`, which must link the shipped archive; runs a program that reaches a Sysl binding,
   whose shims Sysl builds into the cache; makes a package with `avin new` and runs `avin test` on
   it; has `avin lsp` answer `initialize`; and checks that the `.vsix` in the unpacked prefix is a
   valid zip holding `extension/package.json`.
6. **The formula**, `packaging/homebrew/avin.rb` with the version and sha256 filled in, written to
   `release-out/<version>/avin.rb`.

`AVIN_RELEASE_SLOT=<script>` runs the build through a wrapper, as `zsh <script> <dir> <command...>`,
so a release waits its turn behind a test run.

## What is left

The script ends by printing the steps it does not take, each of which other people see:

1. push the stamp to `dev`, then tag the release commit `v<version>` and push the tag;
2. create the GitHub release `v<version>` in `avin-lang/avin` with the tarball;
3. download the asset the release serves and check its sha256 is the one the script printed;
4. copy the filled formula into `Formula/avin.rb` of `avin-lang/homebrew-tap` and push the tap;
5. `brew install avin-lang/tap/avin` and `brew test avin`.

## What an installed compiler needs

`clang`, which links every program, from Xcode's command-line tools; and `sysl`, which builds the
shims of the Sysl bindings a program reaches, and which the formula depends on. A program that
reaches no binding is built with clang alone. The runtime archives and shims the compiler builds go
to the user's cache, `~/Library/Caches/avin/<version>`, never into the installed prefix.

The repository has no license file yet, so the tarball carries none.

## Linux on the Mac

A command is run on Linux, over a copy of the worktree, by

```sh
scripts/linux/run.zsh <command> [<argument>...]
```

in a container of the image `scripts/linux/Dockerfile` describes: Debian 13 with its clang, lld,
LLVM tools, `pkg-config` and OpenSSL, and the Sysl release for the machine, checked against its
release's sums. The container is run by a virtual machine of Avin's own, a colima profile named
`avin` of 4 processors, 6 GB of memory and 30 GB of disk, which the script makes if there is none,
starts for the command and stops after it, so that it holds memory only while a command runs.
Docker's current context is left alone: the script names its own on every command, `colima-avin`, or
the one `AVIN_LINUX_CONTEXT` names, whose engine it neither starts nor stops. The virtual machine sees
none of the Mac's files:
the script copies in what git tracks or would add, and Sysl's `parsing` checkout beside it, as the
container starts, and the copy dies with the container. What outlives a command goes under `/cache`,
a docker volume (`avin-linux-cache`) where the caches of Sysl and Avin are, so the two systems share
no cache and nothing is left in the worktree:

```sh
scripts/linux/run.zsh env LD_PRELOAD=libjemalloc.so.2 sysl build compiler -O2 -o /cache/compiler
scripts/linux/run.zsh zsh -c 'AVIN_ROOT=$PWD /cache/compiler run examples/collatz.avin'
```

Sysl's largest builds, the compiler and its tests, take about 8 GB over glibc's allocator and 3 GB
over jemalloc, which the image carries for them to be run with; over glibc's they swap.

The work runs in the virtual machine, out of marshal's sight, so each command is a job whose memory,
all of the machine's, and deadline are said:

```sh
marshal run --owner avin --kind linux-run --external --mem 6G --deadline 2h -- scripts/linux/run.zsh <command>
```

`colima delete --profile avin --data` gives back the disk, the image and the caches with it.
