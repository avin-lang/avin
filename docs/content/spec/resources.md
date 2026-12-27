---
title: Embedded resources
summary: "Files and directory trees built into a program: the manifest's `resources`, `avin.resources` reading them in place as bytes or as text, a package's own namespace, and how the build keeps them."
weight: 29
---

A program often needs files it cannot count on finding where it runs: fonts, hyphenation patterns,
grammars, templates, a default configuration. **A package names such files in its manifest, the
build puts their bytes into the executable, and `avin.resources` reads them where they lie**, with no
file opened and no copy made. The executable is then the whole program: it runs from any directory,
on a machine that has none of the files.

```hocon
package { name = "typeset", version = "0.1.0" }
resources = ["fonts", "patterns/hyph-*.tex", "grammar.json"]
```

```avin
import avin.resources

main() =
  val font = resources.bytes("typeset/fonts/Body-Regular.otf")
  val grammar = resources.requireText("typeset/grammar.json")
  for name in resources.list("typeset/patterns/")
    println(name)
```

## Naming them in the manifest

**`resources` is a list of paths relative to the package's directory**, under the rules of a C
library's [`sources`](/spec/c-bindings/#c-sources-a-package-ships): none absolute, none with a `..`
segment, so a package embeds only what it ships.

- **A path naming a file embeds that file.**
- **A path naming a directory embeds every file under it**, at any depth. A file or directory whose
  name begins with `.` is passed over (`.DS_Store`, `.git`), and so is a directory holding an
  `avin.hocon`, which is another package. A hidden file is embedded by naming it itself.
- **A `*` matches any run of characters within one name** (`patterns/hyph-*.tex`), never a name
  beginning with `.` unless the pattern's does; `**` is refused, since a directory already means its
  whole tree. A pattern matches files and directories alike, and a directory it matches is embedded
  as a tree.
- **A file named twice is embedded once.** A path that is not there, a pattern matching nothing and
  a directory with no file under it are errors at the entry, so a misspelt path is not an empty
  program:

  ```text
  error: the resource `font` of package `typeset` is not there
   --> typeset/avin.hocon:2:14
    |
  2 | resources = ["font"]
    |              ^^^^^^
  ```
- **A symbolic link is refused**, whether named or met in a tree, naming the link: what it points at
  may lie outside the package, and differs from one checkout to the next. So is anything that is
  neither a file nor a directory.

  ```text
  error: the resource `fonts/current.otf` of package `typeset` is a symbolic link, and a package
         embeds only files of its own
   --> typeset/avin.hocon:2:14
    |
  2 | resources = ["fonts"]
    |              ^^^^^^^
  ```
- **`resources` belongs to a package**: a workspace with no `package` block and a
  [program of one file](/spec/packages/#programs-of-one-file) have no name to keep them under, and
  are refused where they say it.
- **An entry may be a block with an [`if`](/spec/packages/#machines)**, for files one machine needs:
  `{ if = "macos", paths = ["mac"] }`.

**`test-resources` names more, by the same rules, embedded only in the package's own tests**
(`avin test` in it): fixtures do not ship in the program, and a dependency's `test-resources` are
never embedded. A file in both lists is one resource.

## Names

**A resource's name is its package's name, a `/`, and its path from the package's directory**, with
`/` between segments on every machine: `typeset/fonts/Body-Regular.otf`. The package's name comes
first so that **two packages of one program never collide**: each has its own namespace, as each
has its own modules, and a library reads its own resources by the same name whether it is the
program or a dependency of one. A program may read the resources of any package it is built with;
they are as public as the package's modules.

A name is compared byte for byte. Names are case-sensitive on every machine, and Unicode names are
their UTF-8 bytes, neither normalized nor folded; **two files of a package whose names differ only
in case are refused**, since one checkout in two could not hold both. A name that is not valid UTF-8
is refused.

## Reading them

`avin.resources` has seven functions. Only `requireText` and `requireBytes` stop the program for a
name that is not there.

| Function | Answers |
|---|---|
| `bytes(name: string) -> Option[ByteBlock]` | The resource's bytes, in place |
| `text(name: string) -> Option[string]` | The resource as a string, when it is valid UTF-8 |
| `requireBytes(name: string) -> ByteBlock` | The resource's bytes, in place, where it must be there |
| `requireText(name: string) -> string` | The resource as a string, where it must be there |
| `size(name: string) -> Option[int]` | How many bytes it has |
| `exists(name: string) -> bool` | Whether there is one of that name |
| `list(prefix: string = "") -> Vector[string]` | The names beginning with `prefix`, sorted |

- **`bytes` copies nothing.** It answers an [`avin.c.ByteBlock`](/spec/c-bindings/#memory-avin-gives-c)
  whose memory is the executable's own: it is there before `main` and until the process ends, its
  address never moves, and the collector neither moves nor frees it. It is therefore passed to a C
  binding as any block is, and **kept by C for as long as C likes**: a font's bytes handed to
  FreeType's `FT_New_Memory_Face` outlive every Avin object. Each call answers a new block over the
  same memory, owned by the code that called, as any block is.
- **A resource's block is read-only.** `update`, `fill` and `write` on it stop the program, whatever
  they would write, a `fill` of no bytes too:

  ```text
  avin: trap: the `ByteBlock` of an embedded resource is read-only
    at main.avin:7:3
  ```

  The memory is mapped read-only and shared by every process running the executable, so several
  megabytes of fonts cost a process only the pages it reads. A C function that *writes* through a
  resource's block is the binding's error, as a wrong `length` is; a binding that takes such a block
  names a pointer to `const` bytes.
- **`text` answers `None` for a resource that is not valid UTF-8** as for one that is not there;
  `exists` tells the two apart. The string is a copy, a value like any string.
- **`requireText` and `requireBytes` are for a file the program is built with and cannot do
  without.** They answer the string or the block itself, and a name that is not there stops the
  program at the call, naming it and, where one is close, the resource most likely meant: the name
  but for the case of its letters, or within two edits of it, its package's name left out or not.

  ```text
  avin: trap: no resource `data/word.txt`; the nearest is `seek/data/word.txt`
    at main.avin:5:14
  ```

  `requireText` of bytes that are not valid UTF-8 stops it too, with ``the resource
  `seek/data/logo.png` is not valid UTF-8``.
- **`list` answers names in byte order**, which is the order the build embeds them in, the same on
  every machine. `list()` is every resource of the program; `list("typeset/")` is one package's;
  the prefix is a prefix of the name, not a pattern, and names no directory: `list("typeset/fo")`
  answers what `list("typeset/fonts/")` does when nothing else begins so. A prefix nothing begins
  with answers an empty vector.
- **An empty file is a resource**: `bytes` answers a block of no bytes, `text` the empty string,
  `size` zero. A program with no resources answers `None`, `false` and an empty vector.
- **A resource over 2,147,483,647 bytes is refused by the build**, since a block's length is an
  `int`.

## How the build keeps them

**The resources never pass through the compiler.** The driver writes a small C file whose assembly
names each file by its absolute path (`.incbin`) and has the assembler measure its length, with the
table of names and addresses, sorted by name, and clang makes one object of it for the program,
linked with it. The bytes go into the read-only data of the executable (`__TEXT,__const` on macOS,
`.rodata` on Linux), each resource aligned to 16 bytes and followed by a zero byte that is not part
of it. The object registers its table with the runtime before `main`; a program with no resources
links no such object and pays nothing.

- **The object is kept in the build cache by its content**: a key over each resource's name and the
  hash of its bytes, the machine, the compiler's version, `clang --version` and the clang's own file. A build whose
  resources are unchanged finds the object and assembles nothing, whatever else changed; an edited,
  added or removed file changes the key and is assembled anew, which takes clang milliseconds per
  megabyte. Two programs embedding the same files share one object. A file edited while the object
  is being assembled stops the build, naming it, rather than leave an object whose bytes its key
  does not name.
- **The build is reproducible**: the order is the names' byte order, and nothing of a file but its
  name and bytes is kept: no time, owner, mode or absolute path.
- **`avin run` and `avin test` build the program again when a resource changes**: a resource's
  path, size and modification time are part of what they keep a built program by, as a C source's
  are.
- **`avin check` and the language server read the manifest's entries and report what is wrong with
  them**, a path that is not there or a symbolic link, and embed nothing. Resource names are
  strings: a name the program asks for and no package holds is `None`, or a trap of `requireText` and
  `requireBytes`, when it runs, not an error of the build, since which packages are present is the program's to decide.
- **The build's log of its phases** has, for a program with resources, a line `phase=resources`
  with the number of files, their bytes, and whether the object was assembled or found
  (`files=12 bytes=3483921 assembled=0`).
- **Under [`avin vendor`](/spec/packages/#vendoring) and for a fetched package** the resources are
  files of the package like any other, covered by its hash in `avin.sum`.

## An example: a font kept by FreeType

```avin
import avin.c.ByteBlock
import avin.resources

@c(type: "FT_Face", release: "FT_Done_Face")
class Face

@c("FT_Error FT_New_Memory_Face(FT_Library library, const FT_Byte *data, length(data) FT_Long size, FT_Long index, out FT_Face *face)", keeps: "data")
private memoryFace(library: Library, data: ByteBlock, index: int) -> Result[Face, int]

bodyFace(library: Library) -> Option[Face] =
  resources.bytes("typeset/fonts/Body-Regular.otf").flatMap(b -> memoryFace(library, b, 0).toOption())
```

FreeType reads the font from the executable's own pages for the life of the face; nothing is copied
and nothing is freed.
