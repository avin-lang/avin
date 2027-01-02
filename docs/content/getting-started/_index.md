---
title: Getting started
summary: Install Avin, run a program, and run the tests.
weight: 5
---

Avin is early in its [roadmap](/compiler/roadmap/): the compiler builds whole programs to native
executables, but the language it accepts is still a small part of the [specification](/spec/).

## Install

**Supported platforms.** Avin runs on macOS on Apple silicon today. Linux, FreeBSD and Windows
(x86-64) are planned, each following the Sysl toolchain's builds for it; [other
platforms](/compiler/other-platforms/) has the plan.

On an Apple silicon Mac, with Homebrew:

```sh
brew install avin-lang/tap/avin
avin --version
```

The release is also a tarball, `avin-<version>-darwin-arm64.tar.gz`, laid out as a prefix: put its
`bin/` on your `PATH`, and `avin` finds the standard library and runtime in `share/avin` beside
itself, through any symbolic link to it. It never writes there: the runtime archives and binding
shims it builds are kept in `~/Library/Caches/avin/<version>` (`$XDG_CACHE_HOME/avin` or
`~/.cache/avin` elsewhere; `AVIN_CACHE` names another directory), and so are a program's executables
and what its builds keep for the next, in a directory of the program's own under `build/` there.
Nothing is written beside the program. The packages a program depends on are fetched into `avin/pkg` in
the user's cache directory whatever `AVIN_CACHE` says: it names the directory of builds only
([fetched packages](/spec/packages/#fetched-packages-and-avinsum)).

What an installed `avin` runs:

- **clang**, which links every program: Xcode's command-line tools (`xcode-select --install`)
  provide it on macOS, and the distribution's packages on Linux
  (`sudo apt install clang llvm pkg-config`). It is the `clang` on `PATH`, or the one `AVIN_CC` names (`AVIN_CC=clang-18`, or a
  path), which Sysl is told of too.
- **sysl**, which builds the shims of the Sysl bindings a program reaches, and the runtime archive
  when the shipped one does not match the runtime's sources. A program that reaches no binding needs
  no Sysl at all, since the runtime ships prebuilt; the standard library's string case mapping,
  files, processes and threads are bindings. Homebrew installs it with Avin.

A missing tool is reported by name, with what installs it.

## Build from source

Working on the compiler, the library or the runtime needs:

- Sysl 0.25.0 or later, with a checkout of Sysl's `parsing` package at `../../sysl-lang/parsing` relative to
  the repository: the repository is cloned into a directory named for its organization
  (`avin-lang/avin`), beside a `sysl-lang` directory holding `sysl-lang/parsing`
- clang on `PATH`

From the repository root:

```sh
sysl build compiler -o compiler/avin
./compiler/avin build examples/hello.avin
./hello
```

`avin build file.avin` writes `./file`, and `-o` chooses another path. A package's executable goes
to `.avin/bin/<package>` under the package's root instead, and a directory of modules' to
`.avin/bin/<directory>` under it, so it never lands beside the sources; `avin build` says where it
wrote, and refuses a path that is a directory or one of the program's source files. `avin check` checks a program
without building it, and `avin emit-llvm file.avin -o file.ll` writes its LLVM IR. A checkout's
`compiler/avin` finds the standard library and runtime in the checkout; `AVIN_ROOT` names another
location, and is only for development: an installed `avin` needs no setting.

`avin run` builds a program and runs it in one step:

```sh
./compiler/avin run examples/hello.avin
./compiler/avin run my-program -O0 -- first second
```

The program writes to the terminal as it runs, and `avin run` exits with the program's own status;
when a trap stops the program, the status is 128 and the signal's number, as a shell reports it.
The program, and whatever it starts, ends with `avin run`: a signal that stops `avin run` is passed
on to it, and even an `avin run` killed outright takes it along. Everything after `--` is passed to the program as its arguments. The executable is kept in the
program's own directory in the cache ([running and testing](/compiler/#running-and-testing)), and the
next run of an unchanged program starts it without building it again. Any change to the program's
sources, the standard library, the runtime or the compiler builds it again, and every build, `avin
build` and `avin test` included, keeps what it made of each function there too, so a rebuild after an
edit makes again only what the edit can change ([incremental builds](/compiler/#incremental-builds);
`AVIN_INCREMENTAL=off` turns it off). `avin clean` removes the program's cache and `avin clean --all`
every program's; either is always safe.

What the compiler warns of in the program's own files goes to standard error before the program
starts, and every `avin run`, `avin test` and `avin build` says it again until the source is mended,
a run that finds the program already built included.

The cache looks after its own size: builds keep it within 5G, removing what was used longest ago
first, and clear away what interrupted builds, older versions of Avin and programs that are no longer
there left. It may hold up to twice that while all of it was used within the hour, and less when the
disk is short of space. `AVIN_CACHE_LIMIT`
sets another limit (`20G`, `500M`, or `off` for none). `avin cache info` shows what it holds, the
largest programs first, `avin
cache trim` trims it now, and `avin cache clean` empties it (`--older-than 7d` for only what has not
been used for a week, `--packages` for the fetched packages too).

A program is a source file or a directory: `avin run my-program` builds every `.avin` and `.lavin`
file under `my-program/`. `build`, `run` and `test` all take `-O0` or `-O2`, and build at `-O2` by
default. `build` and `emit-llvm` also take `-g`, which builds the program with debug information
for a debugger such as lldb: [Debugging](/getting-started/debugging/) shows a session.
`run` and `build` take `--profile`, which counts and times the calls of the program's functions:
[Profiling](/getting-started/profiling/) finds a slow one.

`run` is the default command and the current directory the default program, so inside a package
(or a directory of `.avin` files) these are all the same:

```sh
avin
avin run
avin run .
```

`avin hello.avin -O0 -- first second` is `avin run hello.avin -O0 -- first second`: a first argument
that is not a command name is the program to run. Options with no program before them, as in
`avin -O0` or `avin -- first`, are for the current directory's program. `parse`, `check`, `build`,
`emit-llvm`, `run` and `test` likewise take the current directory when no program is named (`avin
build`, `avin check`, `avin test`); `tangle` and `weave` always name their file. A directory with no
`avin.hocon` above it and no `.avin` or `.lavin` files is not a program, and `avin` there says so.
Leaving the program out always means what naming `.` does. At the root of a workspace, `check`,
`test`, `fmt` and `doc --check` go over [every member](/spec/packages/#commands-over-a-workspace).

A command name is always the command. A file or directory named like one is reached by a path that
is not the bare word: `avin ./test`, or `avin run test`. A first argument that is neither a command
nor an existing path is refused with the list of commands.

## Literate programs

A `.lavin` file is a Markdown document whose lines indented four columns are the program
([Literate source](/spec/declarations/#literate-source) has the rules). Every command that takes a
source file takes one, and a directory program may mix `.avin` and `.lavin` files freely.
`examples/digits.lavin` is one. Two commands run each half of a literate system on its own:

```sh
./compiler/avin tangle examples/digits.lavin
./compiler/avin tangle examples/digits.lavin -o digits.avin
./compiler/avin weave examples/digits.lavin -o digits.html
```

- **`avin tangle`** prints the program with the prose stripped and the four columns taken off, line
  for line with the document, so line 30 of what it prints is line 30 of the file. It shows exactly
  what the compiler reads, which is the first thing to check when a literate file misbehaves: a
  block indented that should not have been, or a fence that swallowed a function.
- **`avin weave`** renders the document as one HTML page, with its stylesheet inside it: the prose
  as Markdown with GitHub's extensions, and every program block, and every fenced block marked
  `avin`, coloured by the compiler's own lexer. Without `-o` the page goes to standard output.

Both read the file as a build does, so a file the compiler refuses (a tab in an indentation, a fence
never closed) is refused with the same diagnostic, and neither needs the library or the runtime.

## Testing a program

A test is a function marked `@test` that takes nothing and yields nothing. It passes by returning,
and fails by stopping, which a failed assertion does:

```avin
clamp(n: int, low: int, high: int) -> int = if n < low then low elif n > high then high else n

@test("clamps below the low bound")
below()
  assertEq(clamp(0, 1, 3), 1)

@test
leavesInRange()
  println("clamping 4")
  assert(clamp(4, 1, 3) == 4, "four is left as it is")
```

`assert(condition)` and `assert(condition, message)` stop the program when the condition is false;
`assertEq(actual, expected)` stops it when the two differ, showing both in their `Debug` form. Each
reports the place of the assertion itself. `assertEq(actual, expected, message)` adds a message in
parentheses after "assertion failed", which names the case a table-driven test failed on:

```avin
grade(score: int) -> string = if score >= 90 then "A" else "B"

@test("grades each score")
grades()
  for (score, letter) in [(95, "A"), (70, "B")]
    assertEq(grade(score), letter, s"score $score")
```

A failure reads `assertion failed (score 80): expected "A", found "B"`. The message is evaluated
only when the assertion fails, and an empty one leaves the parentheses out.

`avin test` builds the program's tests into one executable and runs each test in a process of its
own, so a test that traps stops only itself. A test's process, and whatever it starts, ends with the
test — passed, failed, trapped or timed out — and with `avin test` itself, however that is stopped:

```sh
./compiler/avin test my-program
./compiler/avin test my-program "low bound"
./compiler/avin test my-program "low bound" "high bound" clamp
```

With no program named, `avin test` tests the current directory. The first argument that names an
existing file or directory is the program, and every other argument is a filter: `avin test "low bound"`
filters the current directory's tests, and `avin test . low` filters when a path called `low` also exists.
A filter runs the tests that have its text, in the same case, anywhere in their description, in the
name of their function, or in their file's path as the report shows it; one found in a file's path
runs every test of that file ([tests](/spec/declarations/#tests)). A filter found in no test is a
mistyped filter rather than a run that passed: `avin test` writes ``avin: no test matches `low bund` ``
to standard error and exits with 1.

Several filters run every test that any of them selects, each test once, from one executable, so after
an edit they cost one build where the same filters in turn cost one each. A filter found in no test is
named, and none of the tests the others select are run. The tests of several files are run by
their paths, after the program: `avin test . tests/clamp_tests.avin tests/range_tests.avin`.

A run of some of the tests, by a filter or by a file or directory, compiles only what those tests
reach, so after an edit it is ready sooner than a run of them all. The whole program is still checked,
so an error in any of its files is reported whichever tests are asked for. Run without a filter first,
`avin test` leaves an executable of every test, and any filter then runs from that until a source
changes; of filters used in turn on the same sources, each adds its tests to the executable the last
one left.

Inside a package, naming one of its source files or directories runs only the tests in it. The whole
package is checked, its `tests` directory being one program with it, and the first line says what ran:

```sh
cd my-package
avin test tests/clamp_tests.avin
avin test tests/clamp_tests.avin "low bound"
```

```text
running 2 of 14 tests in tests/clamp_tests.avin
```

A path inside the package that holds none of its source, such as `README.md`, is refused, and one
whose files hold no test fails the run as a filter that matches nothing does.

The report is written as the tests finish, at most twice a second, so a log read while the run is
alive is current. SIGTERM or SIGINT writes out the rest at once, lists every test and build still in
progress with the time it has taken, and exits with 143 or 130. `--prefix` puts each file's path and
a colon before every result line, for output that shares a log with other runs. `--no-times` leaves
out every duration, on each result line and in the summary (`3 passed, 1 failed`), so the report is
the same on every run and can be compared with a saved one; it combines with `--prefix`, a filter
and a path.

```text
running 2 tests

clamp.avin
  ok    clamps below the low bound  2ms
  FAIL  leavesInRange               1ms
        assertion failed: four is left as it is
        at clamp.avin:10:3
        > clamping 4

1 passed, 1 failed — 4ms
```

Tests are grouped by the file they are written in, in the order they are declared. A failing test
shows why it failed, wrapped at spaces to fit 76 columns with no quoted value or backquoted span
broken, with the place on a line of its own, then everything it printed, each line after `>` as it
was printed; a passing test's output is not shown. The place names its file as the heading does, by
its path from the program's root: `at seek/dates.avin:20:3` under `seek/dates.avin`. The exit status
is 1 when any test failed. A second argument keeps only the tests whose name or file contains it. A program built for its tests need not have `main`, and `avin run` and
`avin build` never run its tests.

A test may answer with a `Result[unit, E]` instead, failing on an `Err`, and `@test` may say more
about running it: `should_trap` for a test that passes by trapping, `timeout: 5` for a limit of its
own, `ignore: "why"` for one that is checked and not run. `@setup` and `@teardown` mark functions run
around each of a module's tests, and `@setup_all` and `@teardown_all` once around them all. A file
whose header says `@tests` holds fixtures and helpers only the tests may use, and only `avin test`
builds. A test can also assert that a piece of source does not compile:
`` assertRefused(source, "yields `int`, not `string`") `` from `avin.testing` checks the source as one more
module of the program, with the compiler running the tests, and fails unless an error holds the text.
The [declarations chapter](/spec/declarations/#tests) has the details.

## Packages

`avin new` writes a package: a directory with an `avin.hocon` manifest, a module, a test and a
`.gitignore`. `--lib` makes a library, which has no `main`:

```sh
./compiler/avin new hello
./compiler/avin run hello
./compiler/avin test hello
./compiler/avin new geometry --lib
```

```hocon
package {
  name = "hello"
  version = "0.1.0"
}

dependencies {
  geometry { path = "../geometry" }
  json { git = "github.com/owner/json", version = "1.4.0" }
}
```

Every command takes a path anywhere in a package and compiles the whole package, with the packages
it depends on: `avin run hello/main.avin` and `avin test hello/tests` both mean `hello`. A
dependency's modules are imported by their own names. `avin build` names the executable after the
package and writes it to `.avin/bin/` under the package's root (`hello/.avin/bin/hello`), which the
`.gitignore` `avin new` writes ignores; `-o` chooses another path. Fetched packages are kept in the machine's cache, and `avin.sum` beside the manifest records
what each one hashed to; commit it. `avin add github.com/owner/json@1.4.0` writes the dependency
into the manifest and fetches it, and without `@1.4.0` takes the highest release. `avin tidy` rewrites it to exactly what the package uses, and
`avin tidy --check` fails when it is not. The [packages chapter](/spec/packages/) has the rest.

A program of one file uses packages too, with no manifest: its first lines name them, after a
`// avin.hocon` line, in the comment lines under it, written exactly as a manifest's `dependencies`
block is. A `#!` line may come first, so the file runs as a command:

```avin
#!/usr/bin/env avin
// avin.hocon
// dependencies {
//   json { git = "github.com/avin-lang/json", version = "0.1.0" }
// }

import dev.avinlang.json

main(args: Vector[string])
    ...
```

```sh
chmod +x tool.avin
./tool.avin data.json
```

`avin run`, `build`, `check` and `test` fetch what the header names into the same cache, and the
hashes go in `tool.avin.sum` beside the file. A blank line ends the header. Run through its `#!`
line, `./tool.avin data.json` is `avin ./tool.avin data.json`, and every argument after the file is
the program's own; `avin run tool.avin -O0 -- data.json` keeps the usual rule, with `-O0` avin's. The
[packages chapter](/spec/packages/#programs-of-one-file) has the rules.

## The interactive session

`avin repl` starts a session: each declaration, import, statement or expression entered is checked,
built and run at once. An expression's value is shown with its type and kept under the next name
`res0`, `res1`, …; a `val` or `var` is shown by its own name, and a function by its header. A
value is shown by its `Debug`, and an instance of a class the session declared with no `Debug` of
its own in the form [a derived `Debug`](/spec/equality-and-memory/#display-and-debug) writes, the
class's name and its constructor's parameters, `hall: Light = Light(false)`: each `val` and `var`
shown the same way, a parameter that is neither, or is private, as `_`, a function as `<function>`,
and an instance already being shown further out as `…`. A class none of whose parameters can be read
is shown by its name. `println` and interpolation still need the class's `Display`. A declaration is echoed as it
would be written, a data type's variants two columns in:

```avin
avin> 1 + 2
res0: int = 3
avin> val greeting = "hello"
greeting: string = "hello"
avin> twice(n: int) = n * 2
twice(n: int) -> int
avin> twice(res0)
res1: int = 6
avin> import avin.threads.spawn
avin> val worker = spawn(() -> twice(21))
worker: Thread[int] = Thread[int]
avin> worker.join()
res2: int = 42
```

A session is a program that grows. Imports go to its top, and everything else into `main`, each
input a block nested in the one before it, so a name entered again hides the earlier one from the
inputs after it. A declaration of types is a module of its own, and so is a function or a `val` that
uses no `var` or other local of the session's code, so the classes and functions entered after it
can call or read it, and keep the one they were declared after when it is entered again:

```avin
avin> twice(n: int) = n * 2
twice(n: int) -> int
avin> class Doubler
    |   run(n: int) -> int = twice(n)
    |
class Doubler
avin> twice(n: int) = n * 3
twice(n: int) -> int
avin> Doubler().run(4)
res0: int = 8
```

A function entered with the name of the newest functions before it and other parameter types is one
more overload of them, as it would be in a file; with the same parameter types it replaces the one it
matches. An overloaded name is a value only where a function type is expected, as in a file:

```avin
avin> show(n: int) -> string = s"int $n"
show(n: int) -> string
avin> show(s: string) -> string = s
show(s: string) -> string
avin> show(1) + " " + show("a")
res0: string = "int 1 a"
avin> val f: (string) -> string = show
f: (string) -> string = <function>
```

A function or `val` that uses a `var` of the session's stays in its code, where declarations cannot
reach it; and the session's code sees a type declared again in place of the earlier one, so a new
declaration is refused where earlier code no longer checks against it. After each input the whole
program is built, through the same cache `avin run` uses,
and run; what the earlier inputs write is not shown again. That costs something worth knowing: an
earlier input runs again each time, so its side effects repeat, unseen, and a value it computes
afresh (a random number, the time) may differ from the one shown when it was entered. An input that
does not check, traps, or ends the program is left out, and the session goes on without it; a
diagnostic or a trap names its place in the input as it was typed.

A trap in an actor's code can come after its input has ended, when nothing is running any more, or
only when a later input runs the earlier ones again. The next run in which it happens reports it,
before what the newest input shows, and no run after that does. A trap in an earlier input that stops
the program, such as one in a thread, refuses the newest input, so it is reported for each input it
refuses, followed by a line saying so. `:reset` clears the session of what traps.

```text
avin: trap in Counter#1: division by zero
  at an earlier input
res3: int = 2
```

The compiler's warnings about an input are written as `avin check` writes them, before what the input
shows, or beside its errors where it has some too:

```text
avin> val item = "tea"
item: string = "tea"
avin> {item: 4}.size
warning: the key `item` is the string "item", not the value of `item`
 --> <input>:1:2
  |
1 | {item: 4}.size
  |  ^^^^
  |
  = note: write `"item"` for the string, or `(item)` for the value

res0: int = 1
```

An input is warned of once, when it is entered, and the inputs after it do not bring its warnings
back. A value nothing uses is no fault at the prompt, and the warnings of the program's own modules
are left to `avin check`.

An input that opens a block (an `if`, a `for`, a function's body, a value's body indented under
`val q =`, a type's declaration with its members) goes on over the lines after it until an empty
line, whatever the block's first line declares; so does one with a bracket left open or ending with
an operator. An input whose words hold a mistake no later line mends, such as a number literal
`1_000_`, is complete at once and gets its error. At a terminal the input is edited whole: Enter on an unfinished input
begins a new line under a `|` prompt, indented for what the line above opened, and the arrow keys
move through its lines and, past the first or the last, through the inputs entered before. Tab
completes the name before the cursor (a local, a declaration, a member after a `.`, a module after
`import`), listing the choices when there are several, and indents at a line's start. Ctrl-C
abandons an input or stops a running one, and Ctrl-D on an empty input ends the session. Read from a
file or a pipe, the session prints no prompts.

| Command | |
| --- | --- |
| `:type <expression>` | the expression's type, without running it or warning of anything in it |
| `:imports` | the session's imports |
| `:load <file>` | each import and top-level declaration of the file, entered in turn; a `main` in it becomes a function the session can call |
| `:reset` | forget every input |
| `:help` | the commands |
| `:quit` | end the session |

In a package, or a directory holding a program, the session may import the program's modules, and
reads its dependencies; the program's own root module, with its `main`, is left out, the session
taking its place.

### Piped input

Away from a terminal, `avin repl` reads its standard input a line at a time, enters each input as it
would be at the terminal (a block over several lines ends at an empty line or at the end of the
input) and shows what it shows there, with no prompt, banner or editing code, so a session can be
reproduced from a file:

```sh
printf 'val x = 40\nx + 2\ntwice(n: int) -> int\n  n * 2\n\ntwice(x)\n' | avin repl
```

```text
x: int = 40
res0: int = 42
twice(n: int) -> int
res1: int = 80
```

What an input that works shows goes to standard output, and its warnings, which are no failure, to
standard error. What one that fails says (its diagnostics, a
trap, a refusal) goes to standard error, the session leaves that input out as it does at a terminal,
and carries on with the lines after it. At the end of the input, or at `:quit`, the session ends with
status 0 when every input worked and 1 when any failed, so a script can tell a clean run from one
that was not.

### A transcript of piped input

`avin repl --echo` reads piped input the same way but writes the transcript a terminal session would
show, for a page that shows a session: before each input the prompt (`avin> `, and `    | ` before
each further line of an input over several lines), then the input exactly as read, then its answer.
An empty line and a comment line are shown after the prompt like any other, and a comment line is no
input. Everything goes to standard output, an error or a warning in place under its input, and the status is still
1 when any input failed. At a terminal `--echo` does nothing more.

```sh
printf 'val x = 40\nx + 2\ntwice(n: int) -> int\n  n * 2\n\ntwice(x)\nundefinedName\n' | avin repl --echo
```

```avin
avin> val x = 40
x: int = 40
avin> x + 2
res0: int = 42
avin> twice(n: int) -> int
    |   n * 2
    | 
twice(n: int) -> int
avin> twice(x)
res1: int = 80
avin> undefinedName
error: `undefinedName` is not defined
```

## Formatting

`avin fmt` rewrites every `.avin` and `.lavin` file under the paths it is given (the current
directory when there are none) in Avin's one style, and `avin fmt --check` lists the files that are
not in it, names the command that rewrites them, and fails, for a build or a commit hook:

```sh
./compiler/avin fmt hello
./compiler/avin fmt --check hello
```

Each block level is two spaces in, and a line is broken only past the width, 100 characters unless
the package says otherwise, its indentation counted and a comment after its code not. The bracket
broken is the outermost on the line: a call's arguments, a parameter list, a tuple or a collection
literal, one item to a line, a step in, a comma after the last item and the closing bracket on a
line of its own; an item still too long is broken the same way in turn. The only argument of a call
never stands alone between its brackets: it starts right after the opening one, the closing one
follows its end, and the break is inside it, after a lambda's `->`, before an `else` or an operator,
or in a list of its own. A string is never broken
inside, and a line that cannot be made to fit, a long name or string, is left as it is. A list
written one item per line, its opening bracket ending a line and its closing one starting one,
stays that way though it would fit, and a list written on one line that fits stays on it. A parameter
list with comments above its parameters or after them is written one parameter per line, laid out as it
would be without them, and so is a tuple whose parts have names. A [union](/spec/unions/) a `type`
declares is written one member per line, each after a `|`, where it is too wide for one line or its members
were spread over several. A comma after the last item is left
out where the closing bracket follows it on the same line.

The width is the package's to choose, in its `avin.hocon`, and `--width` chooses it for one run:

```hocon
fmt { width = 72 }
```

```sh
./compiler/avin fmt --width 80 hello
```

A file takes the width of the `avin.hocon` nearest above it, or 100 where there is none or it names
none; `--width` overrides both. A width is a whole number above zero, and any other is refused.
A sequence or set literal of short numbers, characters, strings, booleans or names is
instead filled, as many items to a line as fit, so a table stays a table, and so are a call's
arguments when they are all such literals, as in `Vector(0, 1, 2, …)`. A line `/// text` of a
[doc comment](/spec/declarations/#doc-comments) is written `// text`. A comment above a
statement is written at the statement's indentation, and one that ends a body at the body's. Comments and blank lines stay where they are, at most one blank line in a row, except
that a function's signature and its clauses stay together with no blank line among them. In a
literate file only the program is formatted, inside its four-column margin. A file that does not
parse is left alone and its errors are reported. The [decisions](/spec/decisions/) list the style
in full; the language server formats with the same rules.

## API documentation

`avin doc` writes a program's API documentation as a static site: a page per module, listing every
public declaration with its header and its [doc comment](/spec/declarations/#doc-comments), and an
index of the modules with a box that searches every name. A type named in a signature links to its
declaration, in another module, a dependency or the standard library, whose pages the program reads
are written beside its own. The pages are plain HTML with one stylesheet, light or dark as the
reader's system is, and fetch nothing from anywhere. The standard library's pages are on this site:
[Standard library](/library/).

```sh
./compiler/avin doc hello
./compiler/avin doc hello -o site
./compiler/avin doc hello --check
./compiler/avin doc hello --check --complete
./compiler/avin doc --std -o std
./compiler/avin doc --std --markdown -o docs/content/library
```

- **The program is checked first**, as `avin check` checks it, with every feature on; one that does
  not check is refused with its diagnostics. A package, a directory of modules and one file are each
  documented; a test module, a `private` declaration, and a test or a hook such as `@setup` written
  beside a module's code are not.
- **The pages go to `-o`**, or to `.avin/doc` beside the program, which a package's `.gitignore`
  already names. A directory is written only when it is new, empty, or one `avin doc` wrote before,
  whose old pages it replaces.
- **A block of code in a doc comment is Avin**, and is coloured as Avin in the pages and in the
  language server's hover: an indented block, and a fenced one with no language or `avin`. Fence
  anything else, such as what a program prints or a file's contents, with ```` ```text ````.
- **`--check` writes nothing**, and fails on a doc comment's link that leads nowhere and on a fenced
  block of Avin in one that does not parse, for a build or a commit hook. Without it the same problems
  are warnings. An indented block is not parsed, so it can show a part of a program, such as the arms
  of a `match`.
- **`--complete`**, beside `--check`, also fails on a public declaration that has no description and
  on a module that has no introduction, each told with the file, line and column it is declared at. An
  `impl` and an `export` need none, and a field written in the parentheses after a type's name is
  described by the comment above it or by the type's.
- **A member without a comment of its own shows that of the member it implements or overrides**, a
  trait's or a class's, followed by the name of that member, which links to it. `--complete` counts
  it as described, and the language server's hover shows it too.
- **`--markdown`** writes the same pages as Markdown, for a site made with
  [juicer](https://github.com/sysl-lang/juicer) and its `juicerapi` theme: a page per module,
  `avin-random.md` for `avin.random`, and `_index.md` listing them. Written into a directory of the
  site's `content/`, they are pages of the site like any other, with its header, colours and search.
- **`--std-url <url>`** links the standard library's names to its pages published at that URL
  instead of writing them beside the program's: `https://avinlang.dev/library` for the pages on this
  site, or wherever the HTML pages of **`avin doc --std`**, which documents the whole standard
  library, are published.

## The compiler's tests

```sh
sysl test compiler
```

This runs the compiler's unit tests and every program in `tests/`, which are built and run at `-O0`
and `-O2`.

## Editors

`avin lsp` is a language server for any editor with a Language Server Protocol client:
[Editors](/getting-started/editors/) says what it answers.

## Documentation

```sh
juicer build -s docs -d docs/public
juicer serve -s docs -L
```
