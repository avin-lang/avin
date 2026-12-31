---
title: Sysl bindings
summary: Avin calls Sysl through bindings written in Avin; the compiler generates the Sysl side and lets Sysl check it.
weight: 19
---

Avin's standard library is written in Avin. Where Sysl already provides something — files, processes,
time, hashing, text encoding, C libraries through Sysl's own FFI — Avin code reaches it through a
**binding**: an Avin declaration that names a Sysl function and states its signature in Avin types.

```avin
module avin.fs

@sysl("sysl.fs.read_text")
private readTextRaw(path: string) -> Result[string, SyslIoError]

readText(path: string) -> Result[string, IoError] =
  readTextRaw(path).mapErr(IoError.fromSysl)
```

A binding is a top-level function declaration with no body. `@sysl` takes one string: the Sysl
function's module path and name. Bindings are usually private, with a public function giving the
Avin-shaped API: camelCase names, Avin error types, Avin collections. A binding is otherwise an
ordinary function: it is called, overloaded, given defaults and passed as a value like any other. A
binding that passes its arguments [by name](#arguments-passed-by-name) may leave a parameter with a
Sysl default to Sysl.

```avin
@sysl("sysl.text.to_upper")
upper(s: string) -> string

@sysl("sysl.prints")
write(s: string)
```

A binding whose types do not fit the Sysl function is rejected with Sysl's own message, at the
binding:

```text
error: the Sysl binding `upper` does not match `sysl.text.to_upper`: 's' of 'sysl.text.to_upper' is string, but long was given
```

## How a binding is compiled

1. The Avin compiler collects every binding the program reaches.
2. It generates a Sysl **shim** module: one exported function per binding, with a fixed boundary
   signature. Each shim converts its arguments, calls the named Sysl function, and converts the
   result back.
3. It builds the shim with `sysl build-c`. **Sysl type-checks each shim against the real
   declaration**, so a wrong binding or a Sysl signature change fails the build with a Sysl
   diagnostic that the Avin compiler maps back to the binding. Avin never guesses a mangled name or a
   Sysl memory layout.
4. The shim library is cached by a hash of its source, the Sysl version, the size and date of the
   `sysl` command's file, and the [Sysl packages](#sysl-packages) it depends on, and rebuilt only when
   one of them changes. It is built together with the runtime, so the program holds one copy of Sysl's
   library, and what Sysl and Avin each write to standard output stays in order.

The Avin compiler does not need Sysl's compiler as a library. It needs only the `sysl` command at
build time; the produced executable does not.

## Sysl packages

A binding reaches Sysl's standard library, and any Sysl package the package's manifest names in
[`sysl-dependencies`](/spec/packages/#sysl-dependencies). The binding names the package's function
by the module the package declares it in, as Sysl code importing it would:

```hocon
sysl-dependencies {
  digits { path = "../digits" }
}
```

```avin
@sysl("avintest.digits.digit_sum")
digitSum(n: int) -> int
```

The shim package depends on each Sysl package every package of the program names, so Sysl checks a
binding against the package's own declaration exactly as it checks one against the standard
library, and a library's bindings build in any program that uses the library. A binding to a module
no named package holds is reported at the binding:

```text
error: the Sysl binding `digitCount` does not match `avintest.digits.digit_count`: no module is called 'avintest.digits.digit_count', and nothing declares it: a binding reaches Sysl's standard library and the Sysl packages the manifest names in `sysl-dependencies`
```

A new release of a Sysl package, a different commit, or a change to the sources of one named by
directory builds the shims again; nothing else about it does.

## Associated functions

A binding may name a Sysl type's **associated function**, one declared in the type's body without a
receiver, by its module, the type and its name, as Sysl code importing the type would call it:

```avin
@sysl("sh.sysl.ui.DockArrangement")
data DockArrangement(text: string)

@sysl("sh.sysl.ui.DockTextError")
data DockTextError(line: long, message: string)

@sysl("sh.sysl.ui.DockArrangement.parse")
private parseArrangement(text: string) -> Result[DockArrangement, DockTextError]
```

- **It is a binding like any other**: a top-level function without a body, whose parameters and
  result are boundary types. The type may be one a [mirror](#mirrors) or a [handle](#handles) is
  on, or neither, and the function may answer either, an `Option` or `Result` of one, or anything
  else a binding answers.
- **A target names a type where its last part but one begins with a capital letter**, as a type's
  name does and a Sysl module's never does: `sh.sysl.ui.DockArrangement.parse` is the function
  `parse` of the type `DockArrangement` in `sh.sysl.ui`.
- **A generic type's associated function is named without type arguments** and bound by a
  [generic binding](#generics), whose type parameters Sysl infers at each instance the program
  calls:

  ```avin
  @sysl("avintest.statics.Cell.of")
  cellOf[T: Boundary](v: T) -> Cell[T]
  ```

  A target naming an instance, `avintest.statics.Cell[int].of`, is refused.
- **A mirror or a handle does not bind one as a `static` member**: a static member belongs to a
  trait, and a type keeps what is its own in its companion object. The companion reads the binding
  on the type's name:

  ```avin
  object DockArrangement
    parse(text: string) -> Result[DockArrangement, DockTextError] = parseArrangement(text)

  DockArrangement.parse("left | right")
  ```

  A `static` member without a body in a handle's class or a mirror's `impl` is refused, naming the
  top-level spelling:

  ```text
  error: `parse` is static, which only a trait's member and its implementations are, so a Sysl mirror binds none: bind the Sysl type's associated function at the top level by its module, type and name, as in `@sysl("sh.sysl.ui.DockArrangement.<function>")`, and give the type's companion object a member calling it to read it on the type's name
  ```

Sysl checks the binding as it checks any other, and reports a type the module does not declare, a
function the type does not have and a method of the type's values at the binding, in its words:

```text
error: the Sysl binding `steps` does not match `avintest.statics.Spot.steps`: 'steps' is an instance method of 'Spot' — call it on a value, not the type: a method of a Sysl value is bound in an `impl` of its mirror or in its handle's class
```

## Constants

A module-level `val` with `@sysl`, a declared type and no initializer binds a Sysl constant, named by
its module and name:

```avin
@sysl("sh.sysl.sdl3.KMOD_LGUI")
val kmodLgui: int

@sysl("sh.sysl.sdl3.EVENT_QUIT")
private val eventQuit: long

hasGui(mods: int) -> bool = (mods & kmodLgui) != 0
```

- **It is read once**, as the module's values are initialized, and reading the `val` anywhere, in a
  function, a lambda or another value's initializer, gives the constant.
- **Its type is any type a binding's result may be**, converted as a result is: an integer of any
  Sysl width becomes the declared Avin integer with the same check, so a Sysl `u32` past an `int`'s
  range stops the program as it starts (declare it `long`); `bool`, `real`, `char`, `string` and an
  enum [mirror](#mirrors) cross as they do from a function. A Sysl module-level `val` binds the same
  way.
- **It is a `val`**, never `var` or `lazy val`, with a type and no initializer; `@sysl` takes the
  constant's name alone, and the value binds one constant, so neither a second `@sysl` nor a `@c`
  stands beside it. Sysl declares constants only at a module's top level, so a target naming a member
  of a type is refused.

Sysl checks the constant as it checks a binding, and reports a name the module does not declare, a
function, and a value of a type the `val`'s does not cross from at the value, in its words:

```text
error: the Sysl constant `function` does not match `avintest.constants.twice`: 'avintest.constants.twice' is a function, not a constant: a Sysl function is bound by a top-level function without a body
error: the Sysl constant `wrongType` does not match `avintest.constants.NAME`: an integer is made from a Sysl integer, but the value is string
```

## Arguments passed by name

A binding passes its arguments by position: its first parameter is the Sysl function's first, and
so on. A binding marked **`named`** passes each argument by its parameter's name instead, spelled as
Sysl spells it: each uppercase letter becomes an underscore and its lowercase, as a
[mirror's](#mirrors) fields are, so `onFrame` is `on_frame`. It lists only the parameters it passes,
in any order, and **every parameter it leaves out takes the Sysl function's own default**, which
Sysl evaluates at each call, exactly as for a Sysl caller that leaves the argument out. A binding
never repeats a Sysl default, so it never goes stale when the Sysl function's defaults change.

```avin
@sysl("sh.sysl.ui_sdl.app", named)
private appOf(
    title: string,
    tree: () -> View,
    ground: () -> long,
    width: int,
    height: int,
    onFrame: real -> unit
) -> App
```

`app` declares `on_event`, `font` and `size` between `height` and `on_frame`, with defaults; the
binding passes `on_frame` past them and leaves all three to Sysl. `named` is written after the Sysl
function's name, with `blocking` where the call may also wait (`@sysl("f", blocking, named)`), or
alone on a handle's method bound by its own name (`@sysl(named)`), whose receiver is never named.
Every parameter of a `named` binding has a name, since its argument is passed by it.

A default an Avin caller sees is the binding's own: a binding's parameter may have an Avin default
like any function's, and the Avin caller that leaves it out passes that value, so Sysl's default for
it is not used. Leaving a parameter that has no Sysl default out, or naming one the Sysl function
does not have, is reported at the binding with Sysl's own message:

```text
error: the Sysl binding `framedNoTitle` does not match `avintest.digits.framed`: function 'digits.avintest.digits.framed' was given no value for 'title', and that parameter declares no default
error: the Sysl binding `joinedWrongName` does not match `avintest.digits.joined`: function 'digits.avintest.digits.joined' declares no parameter named 'd' — it takes 'a', 'b' and 'c'
```

## Boundary types

Data crosses the boundary in a fixed set of shapes:

| Avin type | Crossing |
| --- | --- |
| `i8`, `i16`, `int`, `long`, `byte`, `real`, `char`, `bool`, `unit` | By value; Sysl's `u8` is `byte`. An integer result, and an integer a result holds, takes [any Sysl integer](#integer-results); an integer parameter goes into [any](#integer-parameters), and so does a callback's integer answer [too](#callbacks). A `real` goes into and comes out of [any Sysl floating-point type](#real-numbers), `f32` among them |
| `string` | Copied into a Sysl `string` in each direction |
| `Array[byte]` | As a binding's own parameter, a Sysl `[]u8` over the array's bytes, [lent for the call](#filled-arrays), or a copy, copied back after, where the Sysl function may keep it. Held in anything else, copied into a `[]const u8`; out of a Sysl `[]u8`, `[]const u8` or `Buf[u8]`, by itself or held in an `Option`, a `Result` or a collection |
| `avin.c.ByteView` | [Lent for the call](#bytes-lent-for-a-call) as a Sysl `[]const u8` over the same bytes, not copied. Only a binding's own parameter |
| `Array[T]`, `Vector[T]` of any other boundary type | **Copied**, element by element: into a Sysl slice, and out of a Sysl `[]T` or `Buf[T]` into a new array or vector. An array of numbers, booleans or characters as a binding's own parameter is [copied back](#filled-arrays); any other array goes in as a `[]const T` |
| `Option[T]`, `Result[T, E]` of boundary types | Converted variant by variant by the generated shim |
| `data` declared with `@sysl("…")` mirroring a Sysl struct or enum of boundary types | Converted field by field, out of a value of the Sysl type or a [counted reference to one](#a-reference-is-a-value-copied) alike |
| `(T1, T2, …)`, a tuple of boundary types | A Sysl tuple of the same arity, converted part by part in each direction |
| `class` declared with `@sysl("…")` | An **opaque handle** on a Sysl struct, trait or instance of a generic type, or a [generic handle](#generic-handles) on each of its instances: an Avin object owning one counted Sysl reference, released by `close()` or, as a safety net, a finalizer. Its methods are bindings too. |

These shapes nest: a `Result[Option[string], IoError]` crosses, and so do a
`Result[Vector[string], IoError]`, a `Vector[Vector[string]]`, a `Vector[Array[byte]]`, a
`Vector[(string, string)]`, an `Option[(string, (int, long))]` and a mirror whose fields are
`Option`s, collections, tuples or other mirrors. Sysl's `vars()`, a `Buf[(string, string)]`, is
bound as a `Vector[(string, string)]`, and a Sysl `(usize, u64)` as an `(int, long)`, each part
checked as an integer result is.

### Integer results

A binding's integer result takes any Sysl integer, of any width and either sign, converted with a
check into the integer type the binding declares. Avin has no unsigned integers, so a Sysl `usize`
or `u64` result is bound as a `long`, and a narrower type is fine where the values fit:

```avin
@sysl("sysl.math.bigint.BigInt")
class BigInt
  limbs() -> long
```

A value the declared type cannot hold — a `u64` past the largest `long`, an `i64` result bound as
an `int` that does not fit — stops the program where the binding was called, as an Avin conversion
does:

```text
avin: trap: value out of range for long
  at main.avin:13:13
```

An integer a result holds converts the same way, wherever it is: the value of an `Option`, either
side of a `Result`, the elements of an `Array` or a `Vector`, the parts of a tuple, and these nested in one another. A
Sysl `Option[usize]` is bound as an `Option[long]`, a `Result[u32, E]` as a `Result[int, E]`, and a
slice of `u8` or a `Buf[u16]` as a `Vector[int]`. Each value is checked as it is converted, and the
first that does not fit stops the program at the binding's call. A `byte` is not converted: it is
made from a Sysl `u8` only, in a collection as anywhere.

A value of any other type is not converted to an integer, and the binding is rejected:

```text
error: the Sysl binding `upperCount` does not match `sysl.text.to_upper`: an integer is made from a Sysl integer, but the value is string
```

### Integer parameters

A binding's integer parameter goes into whatever integer the Sysl parameter is, of any width and
either sign, converted with a check, as a [callback's answer](#callbacks) is. Avin has no unsigned
integers, so a Sysl `u32`, `u64` or `usize` parameter takes an Avin `int` or `long`, and a `long`
reaches an `i32` or an `i8` too where its value fits. syslui takes a colour this way:

```avin
@sysl("sh.sysl.ui.View")
class View
  background(color: int, radius: int = 0) -> View
```

A value the Sysl type cannot hold — a negative one for a `u32` or a `u64`, one past its largest
value — stops the program where the binding was called, naming the Sysl type by its sign and width.
A handle's method converts its parameters the same way, and a [call that waits](#calls-that-wait)
converts them while its thread is safe for the collector:

```text
avin: trap: value out of range for u32
  at main.avin:11:13
```

A `byte` is not converted: it is passed as a Sysl `u8`. A Sysl parameter whose type is a type
parameter of a generic function, `same[T](x: T) -> T`, says no integer to convert into, and is
given the Avin type itself: `T` is then the binding's `int` or `long`. So is every integer parameter
of a binding to a generic function that infers a type parameter from one of them, as syslui's
`slider[T](value: &Signal[T], lo: T, hi: T, …)` does. An integer goes into an integer only:

```text
error: the Sysl binding `joinNumber` does not match `sysl.path.join`: parameter 2 is an integer, which goes into Sysl only as an integer, but the Sysl parameter is string
```

An integer a parameter holds — in an `Option`, a `Result`, a tuple or a collection — is passed as
the type it is declared and is not converted: an `Option[int]` reaches an `Option[i32]` parameter
only, and the diagnostic for any other says why:

```text
error: the Sysl binding `countOrZero` does not match `avintest.digits.count_or_zero`: 'n' of 'digits.avintest.digits.count_or_zero' is Option[i64], but Option[int] was given: an integer inside an `Option`, a `Result`, a tuple or a collection is passed as the type it is declared, and only a binding's own integer parameter is converted into the Sysl parameter's integer
```

A value narrower than 32 bits crosses widened as the C convention widens it, a signed integer
sign-extended and a byte or a bool zero-extended: as a parameter, and as a callback's answer.

### Real numbers

A `real` goes into whatever floating-point type its Sysl place is — `f32`, the half-precision `f16`
and `bf16`, or `real` itself — and comes out of any of them. syslui-sdl's `app` takes its text size
as an `f32`, and a binding gives it a `real`:

```avin
@sysl("sh.sysl.ui_sdl.app")
appOf(
    title: string,
    tree: () -> View,
    ground: () -> long,
    width: int,
    height: int,
    onEvent: Event -> bool,
    font: string,
    size: real,
    onFrame: real -> unit
) -> App
```

Going in — a binding's own parameter, a mirror's field, a callback's answer — the value is rounded to
the nearest the Sysl type holds, a tie to the one whose last bit is zero. Nothing stops the program:
a value past the type's largest becomes an infinity of its sign, one smaller than half its smallest
subnormal a zero of its sign, and a NaN stays a NaN. `0.1` reaches an `f32` as
`0.10000000149011612`, and `16777217.0` as `16777216`.

Coming out — a result, a mirror's field, a callback's parameter, and a real an `Option`, a `Result`, a
tuple or a collection holds — the value is widened exactly, so an `f32` that went out comes back
as the same number. A Sysl `Option[f32]` is bound as an `Option[real]`, and a `Buf[f32]` as a
`Vector[real]`.

As with integers, a real a parameter holds — in an `Option`, a `Result`, a tuple or a collection — is
passed as `real` and not rounded, and a Sysl parameter whose type is a type parameter of a generic
function takes the `real` itself. A binding's own real is passed as it is wherever Sysl takes a
`real`, and rounded only where it does not, so a Sysl function overloaded at `real` and at `f32` is
called at `real`, with the value unrounded. A real goes into a floating-point type only, and is
made from one of the four only — not from Sysl's quadruple-precision `f128`, which Sysl itself
widens a parameter into:

```text
error: the Sysl binding `countReal` does not match `avintest.digits.digit_count`: parameter 1 is a real, which goes into Sysl only as a floating-point number, but the Sysl parameter is long
```

### Collections are copies

A collection crosses the boundary **as a copy**, so neither side ever holds the other's memory. The one
that does not is an [array of bytes](#filled-arrays) by itself, whose storage Sysl reads and writes only
until the call returns:

- **Into Sysl**, an `Array[T]` or a `Vector[T]` parameter becomes a fresh Sysl slice of its
  elements, each converted. A vector's slice is a `[]T`, which the Sysl function may take as a `[]T`
  or a `[]const T`: a vector never changes, so what Sysl writes into its copy is never missed. An
  array the Sysl function may fill [holds what it wrote](#filled-arrays) after the call; any other array
  goes in as a `[]const T`, so a Sysl function that would write into it is refused.
- **Out of Sysl**, a slice or a `Buf` of a boundary type becomes a fresh Avin collection. A binding
  usually declares a **`Vector[T]`**, the immutable sequence the standard library's functions answer
  with; it may declare an **`Array[T]`** instead, a new array no one else holds. Which of `[]T` and
  `Buf[T]` the Sysl function returns does not matter: the shim takes either.

```avin
@sysl("sysl.fs.entries")
private entries(dir: string) -> Result[Vector[string], SyslIoError]

@sysl("sysl.path.join_all")
private joinAll(parts: Vector[string]) -> string
```

A copy costs time in the length of the collection, which is the right trade for a boundary between
two memory models: a vector a binding answers is an ordinary Avin vector, collected like any other,
and the Sysl buffer it came from is released when the shim returns.

A Sysl function that takes a `Buf[T]` parameter rather than a slice is not reached through a
collection: Sysl's own functions take slices. A [mirror's](#mirrors) `Vector` field is, since a
struct that owns its elements holds them in a `Buf`. A collection whose elements do not fit the
Sysl function is reported at the binding, in each direction:

```text
error: the Sysl binding `splitInts` does not match `sysl.text.split`: `Vector[int]` is made from a Sysl `[]I` or `Buf[I]` of any integer type `I`, and the value is none of these
```

No other collection crosses: a `List`, a `Buffer`, a `Map` or a `Set` is converted by the Avin
function that wraps the binding, and an `Array` or a `Vector` crosses only when its elements do.

### Filled arrays

A Sysl function that fills a buffer its caller hands it, as a stream's `read` does, is bound with
an `Array` parameter. An `Array` of `byte`, of an integer type, of `real`, `bool` or `char` that is
the binding's **own parameter** goes in as a slice the Sysl function may write, `[]T`, and when the
function returns, the array holds what it left in the slice.
The function's result says how much it wrote, and the rest of the array keeps what it held:

```avin
@sysl("avintest.digits.fill_digits")
fillDigits(n: long, into: Array[byte]) -> long

main()
  val buffer = Array.fill(6, byte(9))
  println(s"${fillDigits(42, buffer)} $buffer")
```

```text
2 [4, 2, 9, 9, 9, 9]
```

The slice has the array's length and never grows, and an empty array is an empty slice. A handle's
method fills an array as a function does, and a function that takes its slice as a `[]const T` only reads
it. The array is kept as a root of the thread's stack from before the call until it is filled, so it lives
through a collection that runs while the call waits or while its result is made, even where nothing else
holds it.

**An `Array[byte]` is lent for the call**: the slice is over the array's own bytes, which the collector
never moves, so reading or writing a file or a socket copies nothing. What Sysl writes is in the array at
once, and a [callback](#callbacks) that changes the array changes what Sysl reads.

**A Sysl function that keeps the slice is given a copy instead.** Once the call returns the collector may
free the array, and a slice kept in module storage, a structure or a closure would then read memory that
is something else's. Sysl's own compiler checks this where the shims are built, as it does for a
[lent view](#bytes-lent-for-a-call): the shim calls the function as code that only borrows the slice, and
where Sysl finds that the call keeps it, the array is copied into a slice of Sysl's own, and copied back
into the array when the function returns. Nothing is written at the binding, and nothing is refused:

```avin
@sysl("avintest.lent.keep")
keep(n: long, bytes: Array[byte]) -> long
```

- **What is kept is the copy.** The Sysl function may read it for ever. What it writes there after the call
  has returned does not reach the array, nor does what Avin writes in the array reach it.
- **What a callback writes during the call is lost** where the array is copied: Sysl does not see it, and
  the copy back replaces it.
- **Where the check cannot tell, the array is copied**: where the binding also takes handles in an `Option`,
  a collection or a mirror, or a callback given or answering one, since the function may store the slice in
  their values, which Sysl is not shown. A function that hands the slice to a closure is given a copy too,
  since a closure may keep it.
- **The check follows Sysl code.** A C function that Sysl hands the slice to is held to what its Sysl
  declaration says it keeps, and an address Sysl turned into a number is not followed.

**An array of anything else is copied** into a slice of Sysl's own, element by element, and copied back
when the function returns, since an Avin element and Sysl's are converted: a Sysl function may keep that
slice, and what a callback writes in the array during the call is lost.

An array anywhere else — of strings, mirrors or other collections, or held in an `Option`, a
`Result`, a collection or a mirror's field — has nothing to write back into, since Sysl's value and
the Avin one are not alike. It crosses as a `[]const T`, a slice Sysl may only read, so a Sysl type
that would let the function write into it is reported at the binding rather than handed a copy
whose writes are lost:

```text
error: the Sysl binding `names` does not match `avintest.digits.name_all`: Sysl may write the elements of its `[]string`, and an `Array` there crosses as a copy it may only read, so what it wrote would never reach the array: an `Array` is written back only as the binding's own parameter, of bytes, integers, reals, booleans or characters
```

### Bytes lent for a call

Memory that is not on Avin's heap is lent too. A C library lends its pixels or samples as an
[`avin.c.ByteView`](/spec/c-bindings/#buffers), and **a binding's `ByteView` parameter hands Sysl
those very bytes**: the Sysl function takes a `[]const u8` over them, for the time of the call.
A page of pixels goes from the library that drew it to the one
that shows it with only the copy Sysl itself makes:

```avin
@sysl("ui.images.image_from")
imageFrom(pixels: ByteView, width: int, height: int) -> Image

show(page: Surface) -> Option[Image] =
  Some(imageFrom(page.pixels()?, page.width, page.height))
```

A `MutByteView` and a `ByteBlock` are `ByteView`s, and are lent the same way:

```avin run
import avin.c.{ByteBlock, ByteView}

@sysl("sysl.encoding.hex_string")
hex(bytes: ByteView) -> string

main()
  val block = ByteBlock(4)
  block.fill(1, 3, byte(171))
  println(hex(block))
  println(s"[${hex(ByteView())}]")
```

```text output
00abab00
[]
```

- **The bytes stay for the call.** The view is kept as a root of the thread's stack, and it keeps the
  handle that lent it, so a collection during the call, in a [callback](#callbacks) or on another thread
  while a [`blocking`](#calls-that-wait) call waits, frees neither.
- **The lender may not be used while Sysl reads.** A use of it, by any bound method or its `close()`,
  may free or replace the memory, so one made during the call, which only a callback can make, stops the
  program before C is called:

  ```text
  avin: trap: `Frame` was used while Sysl was reading the view it lent
    at main.avin:20:7
  ```

  A function C lent a view, returning while a Sysl call on another thread still reads it, stops the
  program too.
  The view itself may be read, written if it is a `MutByteView`, and lent again: Sysl sees what is
  written, since the bytes are the same. After the call the view is as open as it was.
- **A view is checked where the binding is called**, as at any use: one its lender closed, and one that
  belongs to another thread, stop the program with the view's own reasons, before Sysl runs.
- **Sysl may not keep the bytes, and Sysl's compiler checks it.** The shim calls the function as code
  that only borrows the slice, so a function that keeps it, in module storage, a structure, a closure or
  its answer, is refused where it is bound:

  ```text
  error: the Sysl binding `keep` does not match `avintest.lent.keep`: Sysl keeps its parameter 2 past the call, and a `ByteView` is lent only until the call returns: pass a copy for Sysl to keep, as a `Vector[byte]`
  ```

  An [array](#filled-arrays) is copied for such a function; a view never is, since it is written where a
  copy is not wanted. The same holds for a function that stores the bytes in the value of a handle
  it is passed or called on, and for one that hands them to a closure, which may keep them. The check follows Sysl code: a C
  function that Sysl hands the bytes to is held to what its Sysl declaration says it keeps, and an address
  Sysl turned into a number is not followed. Nor is what is stored in the value of a handle held in a
  collection, an `Option` or a mirror, or one a [callback](#callbacks) is given or answers; there, not
  keeping the bytes is the binding's promise.
- **Sysl only reads.** A function that takes a `[]u8` is refused; bytes Sysl fills are an
  [array's](#filled-arrays).
- **An empty view is an empty slice**, `ByteView()` among them. A view has no slices of its own:
  `slice` answers a new array, which crosses as an array does.

A view crosses nowhere else. A parameter declared `MutByteView` or `ByteBlock` is written `ByteView`,
which takes both; an `Option` of one is an empty view where there are no bytes. Bytes in a collection, a
tuple or a mirror's field, a binding's result, and what a callback is given and answers are an
`Array[byte]`, copied, and the message says so:

```text
error: `Option[ByteView]` cannot cross to Sysl: a `ByteView` is lent to Sysl by itself; where there are no bytes, pass an empty one, `ByteView()`
error: `ByteView` cannot cross out of Sysl: bytes Sysl answers are copied, into an `Array[byte]`
```

```text
error: `Vector[List[int]]` cannot cross to Sysl; a binding's parameters and result are integers of 8, 16, 32 or 64 bits, `byte`, `real`, `char`, `bool`, `unit`, `string`, data types declared with `@sysl` to mirror a Sysl enum or struct, and `Array`, `Vector`, `Option`, `Result` and tuples of these
```

**Avin heap references never enter Sysl memory.** A Sysl container cannot hold an Avin object,
because Sysl's reference counting cannot keep an Avin object alive and the collector cannot see Sysl
memory. That is why a collection crosses as a copy of its elements, never as the Avin array itself,
even an array Sysl [fills](#filled-arrays).
Avin's own collections are written in Avin, so the standard library has no need for Sysl
containers of Avin values.

## Mirrors

A `data` type declared with `@sysl("module.Name")` **mirrors** a Sysl enum or struct: values of
either convert into the other wherever a binding's types hold one.

```avin
@sysl("sysl.fs.IoError")
data IoError
  NotFound
  PermissionDenied
  AlreadyExists
  NotADirectory
  IsADirectory
  DirectoryNotEmpty
  TooManyOpenFiles
  NoSpaceLeft
  Interrupted
  NotOpen
  NotPermitted
  InvalidUtf8(offset: long)
  NoAttribute
  Other(code: int)

@sysl("sysl.fs.read_text")
readText(file: string) -> Result[string, IoError]
```

- **An enum** is mirrored variant by variant: each Avin variant is the Sysl variant of the same name,
  and its fields are the Sysl variant's payload, in order.
- **A struct** is mirrored by a data type with one variant named as the type, whose fields are the
  struct's fields: `data LocalDate` with the one variant `LocalDate(day: int)` mirrors
  `sysl.time.LocalDate`. A field is written in Avin's lowerCamelCase, and the compiler matches it to
  the Sysl field of the same words in snake_case: each uppercase letter becomes an underscore and
  its lowercase, and digits stay, so `restArePositional` is Sysl's `rest_are_positional` and
  `utf8Offset` is `utf8_offset`. A field written with an underscore is an error that names the
  lowerCamelCase spelling, so a field has one spelling. Variants of an enum keep Sysl's names,
  which are PascalCase in both languages, and a variant's fields are matched by position.
- **A field names its Sysl field with `@sysl("name")`** where its words in snake_case cannot reach
  it: a Sysl field named as a built-in type (`string`, `int`) or a keyword of Avin's (`match`),
  which no Avin field may be named. The field keeps its own name in Avin, where it is read, written
  and given by name, and stands for the Sysl field the annotation names:

  ```avin
  @sysl("sh.sysl.ui_highlight.Palette")
  data Palette(keyword: int, @sysl("string") strings: int, comment: int, number: int, type: int, function: int, variable: int, punctuation: int)
  ```

  The annotation is the word alone: a Sysl field Sysl writes quoted, as `` `type` `` is, is named
  `@sysl("type")`, and here needs no annotation at all, since `type` is no keyword of Avin's; the
  compiler quotes every field it reads. Annotating a field whose own words already reach its Sysl
  field is an error, as are two `@sysl` on one field, an argument that is not one string naming
  one Sysl name, two fields standing for one Sysl field, and `@sysl` on a field of a data type that
  mirrors nothing, of a variant of an enum mirror (matched by position) or on a class parameter. A
  name the Sysl struct does not have is reported at the mirror when Sysl checks it, naming the
  field it looked for.
- **A field is a boundary type.** An integer field takes any Sysl integer, converted with a check in
  each direction as an [integer result](#integer-results) is: Avin has no unsigned integers, so
  Sysl's `usize` offset above is a `long`, and a value the other side's type cannot hold stops the
  program where the binding was called. A real field takes any Sysl floating-point type, rounded
  going in and widened coming out as a [real](#real-numbers) is. A collection field is copied as a
  binding's collection is.
- **A `Vector` field takes a Sysl `Buf[T]` or a slice**, whichever the Sysl field is, copied in
  each direction with each element converted by its own rule: a mirror as its Sysl type, a string,
  an integer as the type it is declared, an `Option`, and a vector inside the vector as a slice, so
  a `Vector[Vector[long]]` field is a `Buf[[]i64]`. What Sysl adds to its `Buf` comes back in the
  vector it answers, and the vector Avin gave stays as it was. An `Array` field goes in as a
  `[]const T` only, as an array does that is not a binding's own parameter. syslui's dock keeps its
  places in a `Buf[DockPlace]`, itself a mirrored struct:

  ```avin
  @sysl("sh.sysl.ui.DockArrangement")
  data DockArrangement(left: int, right: int, bottom: int, places: Vector[DockPlace])
  ```

  A field whose elements are not the vector's, or that is no collection, is reported at the mirror,
  naming the field: here a `Vector[int]` mirrors a Sysl `Buf[i64]`, where an integer a collection
  holds goes in as the type it is declared:

  ```text
  error: the Sysl mirror `Wide` does not match `avintest.shelves.Wide`: 'counts' is Buf[long], but a vector field goes in as a Buf[int] or a []int
  ```

- **A field may be a [handle](#handles)**, by itself — not in an `Option`, a collection or a tuple.
  Into Sysl it is passed as a handle parameter is, with the same checks: a closed handle, or one
  another thread owns, stops the program where the binding was called. Out of Sysl each such field
  becomes a handle of its own, as a binding's handle result does. Sysl's `sysl.process.Stdio` holds a
  `File` in `ToFile` and `FromFile`, so the ends of a pipe reach a child's streams:

  ```avin
  @sysl("sysl.fs.File")
  class File
    closed() -> bool

  @sysl("sysl.process.Stdio")
  data Stdio
    Inherit
    ToFile(file: File)
    ToPath(path: string)
    FromFile(file: File)
    FromPath(path: string)
  ```

- A mirror has no type parameters, and none of its fields holds the mirror itself, directly or
  through an `Option`, a `Result`, a collection or another mirror.

Sysl checks a mirror against the type it names when it checks a shim that converts one, so a missing
variant, a field of the wrong type or a name Sysl does not declare is reported at the mirror, in
Sysl's words:

```text
error: the Sysl mirror `IoError` does not match `sysl.fs.IoError`: match on 'IoError' is not exhaustive; missing PermissionDenied, …
```

### A reference is a value copied

A mirror is a value copied across the boundary, so **a Sysl `&T` of the type it mirrors reads into
the mirror exactly as a `T` does**: a binding's result, and the mirror inside an `Option`, a
`Result`, a tuple, a collection or another mirror's field, may be either, and each converts to a
new Avin value that shares nothing with the Sysl one. syslui's dock parses its arrangement into a
counted reference, and the binding names the mirror itself:

```avin
@sysl("sh.sysl.ui.DockArrangement.parse")
parseArrangement(text: string) -> Result[DockArrangement, DockTextError]
```

Sysl's `parse` answers a `Result[&DockArrangement, DockTextError]`. Going in, a mirror is passed as
the value of its Sysl type, which Sysl copies into a counted reference where a parameter or a
mirror's field takes one, the copy lent for the call; a collection of mirrors goes in as counted
references to copies of its elements where the Sysl slice holds references, `[]&T` for a `Vector`
and `[]const &T` for an `Array`. Inside an `Option`, a `Result` or a tuple going in, Sysl takes the
type itself, so a Sysl `Option[&T]` parameter is no `Option` of a mirror:

```text
error: the Sysl binding `areaOrZero` does not match `avintest.widgets.area_or_zero`: 's' of 'avintest.widgets.area_or_zero' is Option[&Size], but Option[mirror_0] (aka Option[Size]) was given
```

What Sysl does to the copy it was lent never reaches the mirror, as with a mirror passed by value.

### Methods of a mirror

A method without a body in an `impl` of a mirror is **bound** to a Sysl method of the value the
mirror is: the one of the same words in snake_case (`dayOfWeek` is `day_of_week`), or the one its
own `@sysl("name")` names. `@sysl(blocking)` and `@sysl("name", blocking)` mark a Sysl method that
may wait, and `named` passes the arguments by name, as on a [handle's method](#handles). A method
with a body is an ordinary method, may call the bound ones, and takes no `@sysl`:

```avin
@sysl("sh.sysl.openssl.Refusal")
data TlsRefusal
  HostMismatch
  Expired
  NotYetValid
  Untrusted
  Other(code: long)

@sysl("sh.sysl.openssl.Error")
data TlsFailure(reason: int, code: long, message: string, verify: long)

impl TlsFailure
  refusal() -> Option[TlsRefusal]
  refused() -> bool = refusal() is Some(_)
```

- **The receiver is converted at each call.** The mirror goes into Sysl as a binding's parameter of
  its type does, into a counted box of its own, and the Sysl method is called on that box, so a
  Sysl method taking `self`, `&self` or `*self` is bound alike. What a `*self` method writes goes
  into the box and is gone with it: a mirror is a value, and the call leaves it as it was.
- **Its parameters and result cross as a binding's do**: a result may be another mirror or the
  mirror itself, an `Option` or `Result` of one, a handle, or any other boundary type, and an
  integer is converted with a check as a binding's integer is.
- **Bound methods may be overloaded** by their parameter types, each naming its own Sysl method.
- Only a mirror's methods may go without a body, and only in an `impl` of no trait: a method
  without a body on any other data type, or one implementing a trait's, is refused as needing a
  body. A data type's body holds its variants, so a mirror's bound methods are always in an `impl`.

Sysl checks each bound method when it checks the shim, and reports a mismatch at the method, in its
own words:

```text
error: the Sysl binding `Verdict.missing` does not match `avintest.digits.Verdict`: type 'digits.avintest.digits.Verdict' has no method 'missing'
```

## Handles

A Sysl value that Avin should hold without seeing inside — a checksum in progress, a mapped file, a
big integer — is reached through a **handle**: a `class` declared with `@sysl` naming the Sysl type.
Its body declares only methods. A method without a body is bound to the Sysl method of the same words
in snake_case (`isEmpty` is `is_empty`), or to the one its own `@sysl("name")` names; a method with a
body is an ordinary method, and may call the bound ones:

```avin
@sysl("sysl.checksum.Crc32")
class Crc32
  update(bytes: Array[byte])
  finish() -> long
  hex() -> string = s"${finish()}"

@sysl("sysl.checksum.new_crc32")
newCrc32() -> Crc32

@sysl("sysl.math.bigint.BigInt")
class BigInt
  sign() -> int
  neg() -> BigInt

@sysl("sysl.math.bigint.parse")
parseBigInt(s: string) -> Option[BigInt]
```

- **Only a binding makes a handle.** A handle has no parameters and no constructor; a binding that
  returns one — directly, in an `Array`, a `Vector`, an `Option` or a `Result`, as a part of a
  tuple, or from a handle's own method — makes the object, holding one counted reference to the Sysl value it was given (a
  value is moved into a reference of its own; a counted reference is shared). A collection of
  handles comes from a Sysl slice or `Buf` of values or of counted references, and each element is
  a handle of its own, closed and collected on its own.
- **A handle goes back into Sysl by itself**: as the receiver of its own methods, or as a parameter
  of a binding or of another handle's method. A trait is always held by a counted reference, and its
  parameter shares the handle's; any other type is passed as the Sysl parameter takes it — by value,
  a copy; as a pointer to the handle's own value; or, at a `&T`, as the handle's own counted
  reference, so what the Sysl function sets through it the handle reads. The same holds where the
  parameter's type names a type parameter of a generic Sysl function, as the `Signal[T]` of
  `put_in[T](s: &Signal[T], v: T)` does: Sysl infers `T` from the handle. A
  [mirror's field](#mirrors) that is a handle is passed the same way, and so is each element of a
  [collection of handles](#collections-of-handles) that is a parameter.
- **An `Option` of a handle that is a parameter goes into Sysl as an `Option`**: `None` is Sysl's
  `None`, and `Some` holds the handle as the Sysl parameter takes it by itself — at an
  `Option[&T]`, the handle's own counted reference; at an `Option[*T]`, a pointer to its value; at an
  `Option[T]`, a copy — checked as a handle passed by itself is, so a closed one stops the program
  at the call. A `shared` handle goes in at an `Option[&sync T]`, or as a copy. sdl3's
  `ask_open_file(callback, window: Option[&Window], …)` takes `Option[Window]`. A handle in any
  other `Option` (of a tuple, of an option), a tuple, a `Result` or any other collection does not
  go into Sysl, nor is it a mirror's field, a callback's answer or held in one; a
  tuple holding a handle crosses out of Sysl as a result, the value of its `Option` or `Result`, or
  a part of a tuple that is one of these, as `accept` answers `Result[(Socket, Address), IoError]`,
  and never sits in a collection. Its Sysl value's fields are not the handle's members.

  ```avin
  @sysl("sysl.net.Address")
  class Address
    port() -> int

  @sysl("sysl.net.Socket")
  class Socket
    connect(to: Address) -> Result[unit, IoError]

  @sysl("sysl.net.resolve")
  resolve(host: string, port: int) -> Result[Vector[Address], IoError]

  @sysl("sysl.net.socket")
  socket(forAddress: Address) -> Result[Socket, IoError]
  ```

- **`close()` gives the value back.** Every handle has it. Closing again does nothing; a bound method
  called on a closed handle, or a closed handle passed to Sysl as a parameter or a mirror's field,
  stops the program at the call:

  ```text
  avin: trap: `Crc32` is closed
    at main.avin:18:13
  ```

- **A handle never closed is given back by the collector**, when it frees the object, through a
  finalizer the shim generates for the class. When that happens is not specified: a value that holds
  something scarce, such as a file, is closed.
- **A handle belongs to one owner at a time.** Its Sysl value is held by a counted reference whose
  count is not atomic, so a handle is never used by two threads at once. Each handle records its
  owner, the code that made it, and every use — a bound method, the handle passed as a parameter or
  a mirror's field, `close()` — compares it with the owner of the code running and stops the program at the call where
  they differ:

  ```text
  avin: trap: `File` belongs to another thread
    at main.avin:31:5
  ```

  The owner is not an operating system thread but whatever the runtime is running: a thread's body,
  a task on the futures' pool (whichever worker runs it), and, once there are actors, an actor, which
  keeps its handles from one message to the next whichever thread runs it. The check is one compare
  of two words, the handle's owner and the running code's, which the runtime sets when it starts
  running something else.
- **A `shared` handle has no owner.** A Sysl value that every thread may use at once is held by a
  `&sync` reference, whose count is atomic, and its handle says so with the word `shared` after the
  Sysl type ([decided](/spec/decisions/#settled)):

  ```avin
  @sysl("sh.sysl.openssl.Server", shared)
  class TlsServer

  @sysl("sh.sysl.openssl.server")
  tlsServer(certificate: Array[byte], key: Array[byte]) -> Result[TlsServer, TlsError]
  ```

  Its owner is never checked, so any thread may call its methods, pass it to a binding or close it,
  and handing it to another thread hands nothing over. A shared handle is everything else a handle
  is: made only by a binding, alone, in an `Option`, a `Result`, a tuple or a collection, or by its own
  method; passed to Sysl as a receiver, a parameter, an element of a collection, a mirror's field or a
  callback's answer; compared by identity; given back by `close()` or its finalizer. Each use takes a
  share of the reference for itself, so a `close()` on another thread at the same moment never gives
  the value back under a call: `close()` gives it back at once where no call is using it, and
  otherwise the last such call does as it returns. A use begun once the handle is closed stops the
  program, as on any handle; closing it again does nothing. A shared handle goes into Sysl as its
  `&sync` reference, a copy of its value, or, as a binding's own parameter or the receiver of its
  method, a pointer to the value; a mirror's field, an element of a collection or a callback's answer
  never goes as a pointer, since no share outlives the call there.

  Sysl checks the word against the value: a handle without `shared` on a value Sysl holds by a
  `&sync`, or a `shared` one on a value it holds by an ordinary `&`, is refused at the class:

  ```text
  error: the Sysl handle `TlsServer` does not match `sh.sysl.openssl.Server`: Sysl holds `sh.sysl.openssl.Server` by a `&sync` reference, whose count is atomic, and the handle holds an ordinary `&`: declare it `shared`, as in `@sysl("sh.sysl.openssl.Server", shared)`
  ```

  Only `shared` lifts the owner: an ordinary handle keeps every rule above, whichever threads a
  shared handle beside it reaches.
- **A trap names the handle by its class**, unless the class's `@sysl` gives it another name after
  the Sysl type, `named: "Name"`, a type's name ([proposed](/spec/decisions/#proposed)). A library
  value that keeps a handle only to carry its owner names the handle for itself, so the trap names
  the type its user holds: a started `Child` keeps one declared `@sysl("avin.rt.Token", named:
  "Child")`, and traps with "`Child` belongs to another thread". The name changes nothing else.

  **Ownership moves with what is handed to code that runs elsewhere.** The handles a thread's body or
  a future's body reaches — captured directly, or through any object or collection — that the
  calling code owns become the body's when it is started, and the caller's next use of one traps.
  When the body returns, what it was given and what it returns are **in transit**, as is a value a
  future or promise is completed with and what a callback given to `onComplete` or `map` reaches: a
  handle in transit is taken by the first code to use it. A future's body, or the function of its
  `map` or `flatMap`, gives up what it was given before its value is published, so the code that
  awaits the value, or a future made from it, may use those handles at once. A value sent on a
  channel is in transit from the send, for the thread that receives it. A value a `Mutex` or an
  `RwLock` keeps is in transit from the lock's making and again whenever a body ends or waits on a
  condition, so it belongs to whichever thread holds the lock and uses it. Both hand on only the
  handles the value's type shows, not those a function value, an `Any` or a trait's object reaches.
  A message sent to an actor hands its handles to that actor ([actors](/spec/actors/#handing-over-ownership)).
  Handing a value over follows what it holds and stops at what is shared between owners — an
  actor's reference, a future, a promise, a channel, a mutex, an atomic, a thread, an executor —
  whose handles keep their owners.
  How a program hands a handle over explicitly is [proposed](/spec/decisions/#proposed).

  The finalizer never checks the owner: a handle is finalized only once nothing can reach it, so no
  other code can be using it, and the collector, which runs finalizers on whichever thread collects
  while every other is stopped, gives its reference back.
- **A handle is compared by identity**, and has no `Display` of its own.

The bytes a handle's method answers may be a view of the handle's own value; they are copied out
before anything else runs, so the Avin array never reads the Sysl value's memory.

### Handles on traits

A handle may name a Sysl **trait**, and then holds a trait object: whatever value the binding that
made it answered, reached through the trait's method table. Its methods are the trait's, a default
one among them, and a method answering the trait is a handle of its own:

```avin
@sysl("syslui.View")
class View
  padding(n: int) -> View

@sysl("syslui.text")
text(s: string) -> View
```

A trait handle is everything a struct handle is: made by a binding's result, alone or in an
`Option`, a `Result`, a tuple or a collection; passed back by itself, as a mirror's field, as a
callback's answer and in a collection; closed; given back by its finalizer; and owned by the code
that made it, its owner checked at every use. Its Sysl parameter takes it as a counted reference,
which the parameter shares, since a trait object is only ever reached through one.

A trait object is two words, its value and its method table, and a handle's object keeps its
reference in one: so a trait handle's reference is kept in a cell of its own, which that word points
at. Every handle's object is the same two words, the reference or the cell and the owner, and a
struct handle is reached as directly as it was; a trait handle's method reads one word more.

### Sysl traits

A Sysl trait that Sysl structs implement, and that Avin should see as a trait, is declared as an Avin
`trait` with `@sysl` naming it ([decided](/spec/decisions/#settled)). A Sysl handle whose Sysl type
implements it names it after `:`, and is then a value of the trait wherever one is expected:

```avin
@sysl("sh.sysl.ui.View")
trait View
  measure(avail: Size) -> Size
  padding(n: int) -> View
  framed() -> View = padding(1)

@sysl("sh.sysl.ui.Editor")
class Editor: View
  text() -> string

@sysl("sh.sysl.ui.text")
text(s: string) -> View

@sysl("sh.sysl.ui.code_editor")
codeEditor(source: string) -> Editor

@sysl("sh.sysl.ui.column")
column(children: Vector[View]) -> View

val e = codeEditor("x")
column([text("title"), e.padding(2)])
```

- **Each method without a body is bound to the Sysl trait's member** of the same words in snake_case,
  or the one its own `@sysl("name")` names, as a handle's are; it is abstract in Avin, whether Sysl
  declares a default for it or not. A method with a body is Avin's own, and may call the bound ones.
  A bound member's parameters take defaults as a binding's do: an Avin default of its own, or,
  marked `named`, Sysl's default for each parameter it leaves out. Every value of the trait, a
  Sysl-made one or a conforming handle, has the member with those defaults; a handle's own
  declaration of the member overrides it, so it takes them and declares none.
  Every member the trait binds is bound in the shim, called or not, so Sysl checks each against the
  Sysl trait: one whose types do not fit, or one the Sysl trait does not declare, is refused at the
  member, in Sysl's words.
- **A value Sysl makes is a handle of a class of the trait's own**, which no program names: a
  binding answering the trait, alone or in an `Option`, a `Result`, a tuple or a collection, makes
  one, and every bound member runs in Sysl. It is a [trait handle](#handles-on-traits) in every other
  way: closed, given back by its finalizer, owned by the code that made it.
- **A Sysl handle conforms to the trait by naming it after `:`**, and has each of the trait's bound
  members it does not declare itself, bound to its own Sysl value. Each such member, and each it
  declares with `override`, is called on that value as the trait's member, through the trait, on
  the same value and with no copy: a method of the Sysl type's own of the same name, private or
  public with other parameters, is never the one called. A callback lent the value by a pointer
  calls it through the trait's pointer object where Sysl forms one, and on the pointer itself where
  it does not, as for a trait with a `&self` member. It is a value of the trait as a
  parameter, an element of a collection, a mirror's field, a callback's answer and a function's
  result, and goes into Sysl as the trait object its own counted reference makes, so what Sysl does
  through the trait the handle sees. The shim tells it from a Sysl-made value by its class. Sysl
  checks that the handle's Sysl type implements the trait, and refuses the class where it does not:

  ```text
  error: the Sysl handle `Gauge` does not match `sh.sysl.ui.Gauge`: a &View needs a type that implements 'View', and Gauge does not
  ```

  A `shared` handle conforms to no `@sysl` trait, and a Sysl handle names nothing else after `:`: no
  superclass, and no Avin trait, which an `impl` makes it conform to.
- **`close()` is a member of every `@sysl` trait.** On a handle it is the handle's own `close()`,
  giving back whichever Sysl value the handle holds; on any other object it does nothing. A handle
  used as the trait is checked as a handle passed by itself is: closed, or owned by other code, it
  stops the program at the call, the trap naming the trait it is passed as.
- **An Avin class does not implement a `@sysl` trait yet.** An Avin object crossing into Sysl as the
  trait needs the adapter the shim generates for it, which is not built; until it is, a class, an
  object, an impl or a trait naming a `@sysl` trait is refused, naming that missing piece.
- A `@sysl` trait holds only methods, and has no type parameters, no parents and no `shared`. A Sysl
  trait Avin only holds, and a generic one, is bound by the `class` form above.

### Collections of handles

An `Array` or a `Vector` of handles that is a binding's parameter, or a handle's method's, goes into
Sysl as a slice of the handles' Sysl values, for the call, as `syslui`'s containers take their
children:

```avin
@sysl("syslui.column")
column(children: Vector[View], spacing: int) -> View
```

- **Each element is checked as a handle passed by itself is**: one closed, or owned by other code,
  stops the program at the call, naming the handle's class, though the others are the caller's own.
- **Each element is shared for the call**: the slice holds a share of each handle's Sysl value,
  taken before the call, made the elements the Sysl parameter takes — the counted references, or,
  where it asks for them, the values or pointers to them. What Sysl keeps of the slice it
  keeps by its own shares, so a column outlives the vector it was made from, and a child closed
  afterwards. A call that [waits](#calls-that-wait) takes the shares before the thread is safe for the
  collector, and makes its slice from them, so it reads no Avin object.
- **A vector is a `[]T`, an array a `[]const T`**, as for every [collection](#collections-are-copies):
  an array of handles reaches only a Sysl parameter that may not write its elements. A Sysl parameter
  that takes a `Buf` is not reached, as for any collection.
- Only the collection itself is a parameter: a collection of collections or of options of handles, a
  `List` of them, an `Option` holding one and a callback answering one do not go into Sysl, and a
  mirror's field holds a handle only by itself.

A slice or a `Buf` of handles, of trait objects as of struct values, comes back out of Sysl as a
vector or an array of handles, each its own, as every collection does, so a tree built on either
side crosses both ways.

### Handles on generic instances

A handle may name an **instance** of a generic Sysl type, struct or trait, with its type arguments in
brackets after the type's name, each written as Avin writes it:

```avin
@sysl("syslui.Signal[string]")
class StringSignal
  get() -> string
  set(v: string)

@sysl("syslui.signal")
stringSignal(v: string) -> StringSignal

@sysl("syslui.text_field")
textField(text: StringSignal, id: int) -> View
```

Its methods are bound at that instance, and it is a handle on that one Sysl type: a generic Sysl
function that answers the instance makes one, and a parameter that takes another instance is
refused when Sysl checks the shim. Each type argument is a boundary type that is one Sysl type —
an integer of 8, 16, 32 or 64 bits, `byte` (Sysl's `u8`), `real`, `char`, `bool`, `unit`, `string`,
or an `Option`, a `Result` or a tuple of these — so the instance is fixed by its name alone:

```text
error: `Vector[int]` cannot be a type argument of the Sysl type a handle is on: each is one Sysl type, an integer of 8, 16, 32 or 64 bits, `byte`, `real`, `char`, `bool`, `unit`, `string`, or an `Option`, a `Result` or a tuple of these
```

Each instance a program binds is its own class, and two classes may name the same instance; one Avin
class for every instance of a generic type is a [generic handle](#generic-handles).

## Calls that wait

A Sysl function that may wait — for a connection, for data on a socket or a pipe, for a process to
end, for time to pass — is bound with **`blocking`** after its name. A handle's method bound by its
own name takes `@sysl(blocking)`:

```avin
@sysl("sysl.net.accept", blocking)
private acceptRaw(listener: long) -> Result[long, SyslIoError]

@sysl("sysl.net.Socket")
class Socket
  @sysl(blocking)
  recv(max: long) -> Result[Array[byte], SyslIoError]
  @sysl("send_all", blocking)
  write(bytes: Array[byte]) -> Result[unit, SyslIoError]
```

While a blocking call waits, its thread is **safe for the collector**, as a thread waiting on a
lock, a channel or a join is ([threads](/spec/threads/)): every other thread goes on allocating, and
a collection runs without waiting for this one. A call that is not declared blocking holds up every
collection for as long as it runs, so a binding that can wait for something outside the program is
declared blocking. On a program's only thread, `blocking` costs two stores and two loads.

The shim keeps the Sysl call away from the Avin heap while the thread is safe, because the collector
may then free any object no frame still holds:

- **Every argument is converted before the call**, so the call reads Sysl copies, never an Avin
  object. The one pointer into the Avin heap is the storage of an array of bytes lent for the call.
- **A [view's bytes](#bytes-lent-for-a-call) are not on the heap**: the call reads them where they are,
  and the view stays held by the calling thread's stack throughout.
- **A handle's method takes its own share** of the handle's Sysl value before it waits, so the value
  outlives the call even if the handle is collected, and its finalizer run, meanwhile. A handle
  passed as a parameter is held the same way: its share is taken before the call, and the copy or
  pointer the parameter asks for is made from that share.
- **The result is converted after the call**, once the thread is running again, since converting
  makes Avin objects. Bytes a handle's method answers, which may be a view of the handle's value,
  are copied into Sysl memory first.
- **A [filled array](#filled-arrays) stays held by the calling thread's stack throughout**, and the
  collector never moves it, so the Sysl function may write the storage of a lent array of bytes while it
  waits. An array that is copied is copied in before the call, and back once the thread is running again,
  after the result is converted. A blocking `read(into: Array[byte])` is bound this way.

`blocking` is written alone and once, and only on a function or a handle's method: a type does not
wait.

```text
error: `blocking` is written alone, after the Sysl function's name: `@sysl("sysl.net.accept", blocking)`
```

## Generics

A binding may be generic, bound once to a generic Sysl function and called at any type its type
parameters admit. Each type parameter is bounded by **`Boundary`**, the types that cross to Sysl as
one Sysl type each: the integers of 8, 16, 32 and 64 bits, `byte`, `real`, `char`, `bool`, `unit`,
`string`, the data types declared with `@sysl` to [mirror](#mirrors) a Sysl enum or struct, and
`Option`s, `Result`s and tuples of these. The binding's parameters and result build on its type
parameters as on any boundary type, in collections, options, results, tuples and callbacks:

```avin
@sysl("avintest.digits.same")
same[T: Boundary](x: T) -> T

@sysl("avintest.digits.first_some")
firstSome[T: Boundary](xs: Vector[Option[T]]) -> Option[T]

@sysl("avintest.digits.applied")
applied[T: Boundary, U: Boundary](x: T, f: T -> U) -> U

same(3)                          // 3
firstSome([None, Some("b")])     // Some(b)
applied(Spot(2, 3), s -> s.x * s.y)
```

The compiler generates **one shim per instantiation** the program uses, wherever in the program it
is used, and Sysl checks each one at its types, so a type argument the Sysl function's own bound
refuses is reported at the binding, in Sysl's words:

```text
error: the Sysl binding `largest` does not match `avintest.digits.larger`: 'digits.avintest.digits.larger' requires its type parameter 'T' to implement 'PartialOrd', but digits.avintest.digits.Spot does not
```

An Avin bound beside `Boundary`, `[T: Boundary & Ord]`, is checked by Avin at the call as any bound
is; the two are not related, and the Sysl function's bounds are Sysl's to check. A collection, which
crosses as a copy whose Sysl type differs by direction, a [handle](#handles), which goes into Sysl
only by itself, and every other class, data type and function are not `Boundary`, and are refused at
the call:

```text
error: `Plain` does not conform to `Boundary`, the bound of `T` in `same`; a value crosses to Sysl as one Sysl type where it is an integer of 8, 16, 32 or 64 bits, `byte`, `real`, `char`, `bool`, `unit`, `string`, a data type declared with `@sysl` to mirror a Sysl enum or struct, or an `Option`, a `Result` or a tuple of these
```

`Boundary` is decided by the compiler from a type's structure, so it is written only as a bound: it
is not a type, and no impl or trait declares it. A generic function passes its own type parameter on
to a binding where that parameter is bounded by `Boundary` too, so a library's public generic
function can wrap a private generic binding:

```avin
echo[T: Boundary](x: T) -> T = rawSame(x)
```

A type parameter that is not bounded by it does not cross:

```text
error: `T` cannot cross to Sysl; a type parameter crosses as the type it is given, which its bound holds to one Sysl type, as in `[T: Boundary]`
```

### Generic handles

A **generic handle class** is a handle on every instance of a generic Sysl type, struct or trait.
Its `@sysl` names the generic type without arguments, and its type parameters are the Sysl type's
own, in order: invariant, as Sysl's are, and each bounded by `Boundary`. Its methods are bound at
every instance, and a method may have type parameters of its own, bounded the same way:

```avin
@sysl("syslui.Signal")
class Signal[T: Boundary]
  get() -> T
  set(v: T)
  paired[U: Boundary](u: U) -> (T, U)

@sysl("syslui.signal")
signal[T: Boundary](v: T) -> Signal[T]
```

Each instance the program uses, `Signal[int]` or `Signal[Option[Spot]]`, is a handle on the Sysl
type's instance at those arguments, a class of its own with its own finalizer, and is passed to a
binding that takes that instance as any handle is. Sysl checks the instance, so a class with the
wrong number of type parameters is reported at the class. A handle names an instance in its `@sysl`
[by its arguments](#handles-on-generic-instances) or has type parameters, not both:

```text
error: a Sysl handle names an instance of a generic Sysl type or has type parameters, the Sysl type's own, but not both
```

A callback whose closure takes one of the Sysl function's type parameters, as `applied`'s does, gives
Sysl nothing to infer the closure's parameter types from; the shim then writes each as the Avin
type's.

## Callbacks

A binding's parameter may take a **function**. Sysl is handed a closure the shim makes of it, so a
Sysl function taking a `&Fn(A) -> B`, a `&sync Fn(A) -> B` or a bare `A -> B` takes any Avin function
of the matching type: a lambda, a closure capturing locals or objects, a method value, a local or a
top-level function, a function value held in a variable.

```avin
@sysl("ui.widgets.on_click")
onClick(button: Button, handler: (Point) -> unit)

@sysl("ui.app.run_every")
runEvery(ms: long, @threaded tick: () -> bool)
```

- **The callback's parameters cross out of Sysl and its result into Sysl**, as a binding's result
  and parameters do: any boundary type, a handle included. An integer Sysl calls it with in a wider
  type is [checked](#integer-results), stopping the program where the binding Sysl is running in
  was called. A function is not a callback's parameter or result, and a binding does not return
  one. A type that does not fit the closure Sysl takes is reported at the binding in Sysl's words:

  ```text
  error: the Sysl binding `wrongParameter` does not match `avintest.callbacks.apply`: the function's parameter 1 is string, but Sysl calls it with int
  ```

- **A handle Sysl only lends the callback is lent for the call.** A parameter Sysl gives by a
  pointer, `*Sheet` or `*Pen`, or by a counted reference it does not let the closure keep, as a
  trait's `&Outline` without `@keeps` where a value of the trait may hold a pointer, is a handle
  whose object holds what Sysl gave, for that call.
  Inside the call it is every other handle, owner-checked: its methods run, and it goes back into
  Sysl as a pointer or a copy where a struct's parameter takes one, and as its counted reference
  where it was lent one. Lent a pointer, it has no counted reference, so a method taking `&self`, or
  a parameter taking a counted reference, stops the program at the call; so does any trait handle
  lent a pointer, which goes into Sysl only by a counted reference:

  ```text
  avin: trap: `Sheet` was lent by a pointer, and its method `seen` takes a
              counted reference
    at main.avin:17:13
  avin: trap: `Sheet` was lent by a pointer, and Sysl takes a counted
              reference here
    at main.avin:20:13
  ```

  When the call returns the loan ends, before Sysl's frame goes, and the handle holds nothing: kept
  past the call, its next use stops the program at the place of that use:

  ```text
  avin: trap: `Sheet` was lent for a call that has returned
    at main.avin:18:3
  ```

  Several parameters are lent at once, each call lends afresh, and calls nest: what an outer call
  lent stays lent through the inner ones. Closing a lent handle, or collecting it, gives nothing
  back. A parameter the closure's type marks `@keeps`, and any counted reference Sysl lets a closure
  keep, as a struct's or that of a trait none of whose values holds a pointer, is a counted handle
  like a binding's result, valid after the call; a `shared` handle is always one.

- **A callback's integer answer goes into whatever integer the closure answers**, converted with
  the same check. Avin has no unsigned integers, so a Sysl closure answering a `u32`, a `u64` or a
  `usize` takes an Avin function answering a `long` (or an `int`), and one answering an `i8` takes
  a `long` too where its values fit. syslui asks its window's colour this way:

  ```avin
  @sysl("sh.sysl.ui_sdl.app")
  app(title: string, tree: () -> View, ground: () -> long) -> App
  ```

  An answer the Sysl type cannot hold — a negative one for a `u32`, one past its largest value —
  stops the program where the binding Sysl is running in was called, naming the Sysl type by its
  sign and width:

  ```text
  avin: trap: value out of range for u32
    at main.avin:10:13
  ```

  A closure whose answer is a type parameter of a generic Sysl function, `answer_any[T](f: &Fn() ->
  T) -> T`, says no integer to convert into, and answers the Avin type itself: `T` is then the
  binding's `long` or `int`. An integer answer goes into an integer only:

  ```text
  error: the Sysl binding `integerForText` does not match `avintest.callbacks.text_op`: the function answers an integer, which goes into Sysl only as an integer, but the closure Sysl takes answers string
  ```

- **A callback's real answer is rounded into whatever floating-point type the closure answers**,
  and a real parameter Sysl calls it with is widened out of whatever floating-point type it is, as
  a binding's [real](#real-numbers) is: a closure `&Fn(f32) -> f32` takes an Avin `real -> real`.

- **Sysl keeps the function alive for as long as it holds the closure.** The closure holds a root of
  the collector, made when the binding is called, so a callback Sysl stores and calls later runs
  even after the Avin code that gave it has let go of it. When Sysl drops the closure, its last
  counted reference, the root goes with it, and the function is collected like any other object.
  A closure Sysl only calls during the binding is dropped when the binding returns. Each call of a
  binding makes a closure of its own: the same function passed twice is held twice.
- **A call runs on the thread that makes it**, with that thread's context: the program's arguments
  and results never move between threads. Calls nest to any depth, Avin calling Sysl calling Avin,
  and a callback may call bindings, blocking ones included. A callback Sysl calls while its thread
  waits in a [blocking call](#calls-that-wait) makes the thread running for the call, so it may
  allocate and collect, and safe again after.
- **A callback belongs to the code that gave it**, as a [handle](#handles) does: one called by any
  other — another thread, a task on the futures' pool, a thread Sysl started — stops the program,
  before any of the function runs:

  ```text
  avin: trap: the callback given to `keep` belongs to another thread
    at main.avin:15:25
  ```

  The place is where the calling code entered Sysl; a thread Sysl started itself has no such place.
- **A parameter marked `@threaded` takes a function any thread may call.** A thread Sysl started,
  which the program never knew, is attached to the runtime for the call and detached after. The
  function is checked where the binding is called: a top-level function, which captures nothing,
  or a lambda, local function or method value whose every capture is a `val` or a parameter of a
  [sendable](/spec/actors/#what-may-be-sent) type or marked `@sendable`. A value of a
  [`@sendable` function type](/spec/types/#function-types), and a parameter marked
  `@sendable`, are taken as they are, since each was checked where it was made or passed to be what
  any thread may run. Any other function value, whose type does not say what it captures, is
  refused, as is a captured `var`, which the other thread would share; a binding with a `@threaded`
  parameter is called by name, never used as a value, so no call escapes the check.
  **A binding with a `@threaded` parameter is `blocking`** whether or not it says so: the Sysl
  call may wait for another thread to call back, and that thread's collections go on without the
  waiting one. A Sysl parameter of type `&sync Fn` needs the mark, and Sysl's refusal says so:

  ```text
  error: the function passed to `f` of `share`, which Sysl may call from any thread, captures `count`, a `var`, which that thread would share with the code here; capture a `val` holding its value
  error: the Sysl binding `shareUnmarked` does not match `avintest.callbacks.share`: Sysl may call the function it is given from another thread, so the parameter that takes it is marked `@threaded`
  ```

- **A trap inside a callback stops the program**, as any trap does, reported at its own place in
  the callback's code, however deep in Sysl it was called.
- `avin.rt.callbacks_held`, a function the runtime offers the library, answers how many functions
  Sysl holds now.

## Relationship to C

A C library is bound directly, by [C bindings](/spec/c-bindings/), which are calls from Avin's own
code rather than through a shim. Until they are built, and wherever Sysl already binds a library
well, a C library reaches Avin through Sysl: Sysl binds the C API with its own FFI, and Avin binds
the Sysl API.

## The runtime is different

The Avin **runtime** — program startup, the collector interface, traps, and the low-level string and
number primitives — is written in Sysl. It is reached through a private ABI that only the compiler
uses, not through bindings. Bindings are the public mechanism, and they are written in Avin. The one
exception is a plain top-level function the runtime offers the library, such as the platform's
sentence for a file-system error: the library binds it by its module and name, `avin.rt.<name>`, like
any Sysl function.
