---
title: Union types
summary: "A | B written in annotations: an anonymous tagged sum, made at a single site, taken apart by match, and the way ? combines distinct errors."
weight: 14
---

A **union type** `A | B` holds a value of `A` or a value of `B`. It is written in annotations only,
never inferred; it compiles to an anonymous tagged sum; a `match` takes it apart by type, and must
cover every member; and `?` uses it to pass on errors of several types from one function.

```avin
type Num = int | long

describe(x: int | string) -> string = x match
    n: int -> s"number $n"
    s: string -> s"text $s"

load(path: string) -> Result[Config, IoError | ParseError]
    val text = readText(path)?           // a Result[string, IoError]
    val doc = parseDocument(text)?       // a Result[Document, ParseError]
    configOf(doc)

describe(3)          // the int becomes an `int | string` at the argument
```

A union is the light choice between types a program already has. A choice that has a name of its
own, variants of its own or methods is a `data` type, and a value of any type at all is an `Any`.

## Writing a union

A union is written wherever a type is written by hand: a parameter, a result, a `val` or `var`
annotation, a field of a data type or a class, a type argument, a part of a tuple or a function
type, and the body of a [type alias](/spec/declarations/#type).

```avin
data Cell(content: int | string)
val cells: Vector[int | string] = [1, "two"]
val pair: (int | string, bool) = (1, true)
f[int | string](x)
type Key = int | string
```

**`|` binds more tightly than `->` and more loosely than everything else in a type.** So:

- `(A) -> B | C` is a function returning `B | C`, and `A | B -> C` a function taking an `A | B`.
  A union of function types puts each in parentheses: `((int) -> int) | string`.
- `Option[A | B]` is an option of a union, and `Option[A] | B` a union one of whose members is an
  option; the two are different types.
- `[]A | B` is `Vector[A] | B`, since the element of `[]` is a name or a parenthesized type;
  `[](A | B)` is a vector of the union.
- `@sendable (A) -> B | C` marks the function type, whose result is the union.
- Parentheses group as anywhere in a type: `(A | B)` is `A | B`.

A union written in a type pattern is parenthesized, as a function type there is, since a `|` in a
pattern separates [alternatives](/spec/operators-and-control-flow/#match): `x: (int | string) ->`
binds a union, and `_: int | _: string ->` is two alternatives, which bind nothing. A type pattern
followed by `|` and a type name is reported with the parenthesized form to write instead:

```avin
v match
  x: int | string -> … // error: a union in a type pattern is written in parentheses,
  // `x: (int | string)`
```

**The parser tells the three uses of `|` apart by position.** Where a type is expected (after the
`:` of a parameter, a field, a binding or a type pattern, after `->` in a signature, inside the
brackets of type arguments, after `type Name =`) it is a union. In a pattern it separates
alternatives, and in a clause head after the arguments it begins a
[guard](/spec/declarations/#clauses). Everywhere else it is the
[bitwise or](/spec/operators-and-control-flow/#operators), or the method `|` of a type that has one.
The positions never overlap: an expression never stands where a type does, and an explicit type
argument list `f[int | string](x)` holds types.

A union goes on with the next line inside brackets or parentheses, and after a `|` that ends a line. In
the body of a [`type` declaration](/spec/declarations/#type) a line may also begin with `|`, the first
member's included, which is how a long union is written:

```avin
type JsonScalar =
  | string
  | int
  | real
  | bool // `true` and `false`
```

## Normal form

A union is a set of members. Before anything else is decided about it, it is brought to a normal
form, so that two unions that hold the same values are one type:

- **Nested unions flatten**: `A | (B | C)` is `A | B | C`, and so is a member that is an alias of a
  union (`Num | string` with `type Num = int | long` is `int | long | string`).
- **Order does not matter**: `A | B` and `B | A` are one type, so two overloads differing only in
  the order are the same overload, and a `Map[int | string, V]` is a `Map[string | int, V]`.
- **A member that converts to another member is absorbed into it**, at a single site without a
  change of meaning, as a subtype does and as a value boxes into a trait it implements: `Dog | Animal`
  is `Animal`, `int | Display` is `Display`, `A | Any` is `Any`, and `A | Nothing` is `A`.
- **A union left with one member is that member**: `int | int` is `int`.

Written out by hand, each of these but flattening and order is a mistake, and an error that names
the type to write:

```avin
val a: int | int = 1 // error: `int` is named twice in this union
val b: Dog | Animal = rex // error: a `Dog` is already an `Animal`, so `Dog | Animal` is
// `Animal`; write `Animal`
val c: string | Any = "x" // error: every member converts to `Any`, so this union is `Any`;
// write `Any`
val d: int | Nothing = 1 // error: `Nothing` adds no value to a union; write `int`
```

Where the members come together through a type argument or an alias, the same cases are absorbed
silently, since nothing written was wrong: `T | int` at `T = int` is `int`, `T | Animal` at
`T = Dog` is `Animal`, `T | string` at `T = int | bool` is `int | bool | string`, and
`Key | string` with `type Key = int | string` is `int | string`. A union so made is the type it is
written out, wherever a value of it goes: with `back[A](a: A) -> A | Display = a`, `back[int](4)` is
a `Display`, and a `Vector[A | Display]` made at `A = int` is a `Vector[Display]`.

Whether a member converts may depend on an impl whose trait argument is such a union itself, as
`impl[A] Same[Loop[A] | Same[int]] for Loop[A]` does. A member converts only where that can be shown
without assuming it, so here a `Loop[int]` is a `Same[Loop[int] | Same[int]]` and no `Same[int]`. An impl
whose union asks the same of ever larger types is an error:

```avin
impl[A] Same[Loop[Loop[A]] | Same[int]] for Loop[A] // error: whether `Loop[Loop[A]]` converts to
// `Same[int]` asks the same of ever larger types
```

Two members that are both supertypes of some third type stay apart: `Named | Pet`, for unrelated
traits `Named` and `Pet`, is a union of two members, even though a `Parrot` may be both (see
[making a union value](#making-a-union-value)). Instances of one generic type at different
arguments are different members: `Option[int] | Option[string]` has two.

A recursive union is a data type: `type Json = Vector[Json] | string` is an alias naming itself, an
error as it is for [any alias](/spec/declarations/#type). A union may name a data type that names
the union back: `data Node(kids: Vector[Node | string])`.

Compiler messages print a union with its aliases expanded and its members flattened, in the order
they were written: `int | long | string`. [`typeOf`](/spec/derivation/#which-instance-typeof), a
field's shape and [`walkMembers`](#what-a-union-value-can-do) have the members in one order, however the
union is written: that of their qualified names, with each ranged, predicate or literal type placed as
if its name began with `opaque`. So `real | "auto" | int` is `int`, `"auto"`, `real`.

## Literal types

A literal written where a type is written is the type whose one value it is, and a union of literals
is a small closed set of values, checked while compiling:

```avin run
type Method = "GET" | "POST" | "PUT"

send(method: Method, path: string) -> string = s"$method $path"

safe(method: Method) -> bool = method match
  "GET" -> true
  "POST" | "PUT" -> false

known(s: string) -> string = s match
  m: Method -> send(m, "/known")
  _ -> s"no method $s"

main()
  println(send("GET", "/"))
  println(safe("PUT"))
  println(known("POST"))
  println(Method.values)
  println(Method.from("PATCH"))
```

```text output
GET /
false
POST /known
[GET, POST, PUT]
None
```

- **The literals** are a string without interpolation, an integer with its sign, a `char`, `true` and
  `false`. An integer literal type is an `int`, or a `long` where the literal is too large for one. A
  `real` is not one, since equal reals need not be one value.
- **The literals of one root in a union are one type**, whatever their order and wherever they come
  from: `Method | "DELETE"` holds four strings. `true | false` is `bool`. Beside other types the set is
  one member: `"auto" | int` has two. A type argument brings them together too: `A | B` at `1 | 2` and
  `2 | 3` is `1 | 2 | 3`, and at `true` and `false` is `bool`, so with `data Two[A, B](v: A | B)` the
  field of a `Two[1 | 2, 2 | 3]` is given where a `1 | 2 | 3` is expected. The values of a set are told
  in the order the program first writes the set in; a set it writes nowhere, which only type arguments
  make, has them from the least: numbers by value, a `char` by its code, strings by their bytes.
- **A literal type is a subtype of its root** (`string`, `int`, `long`, `char` or `bool`) and of every
  literal type that holds its values. It is laid out as its root, so a union of string literals costs
  what a string does, a `Vector[Method]` is a `Vector[string]` with no conversion, and `"GET" | string`
  is `string`, an error naming the type to write. A function varies by it too: a `() -> Method` is a
  `() -> string`, and a `(string) -> int` a `(Method) -> int`. Inside another type one over
  `string` stands beside a class and as an `Any` as a string does: a `Vector[Method]` is a
  `Vector[Method | Dog]` and a `Vector[Any]`. One over a number, a `char` or a `bool` is rebuilt for
  that, as its root is. It has its root's members, traits and operators, and an operation yields the
  root, as on a [ranged or predicate type](/spec/contracts/#ranged-and-predicate-types).
- **A literal has a literal type only where one is expected.** `val m = "GET"` is a `string`, and so is
  the element type of `["GET", "POST"]`; `val m: Method = "GET"` and `val ms: Vector[Method] = ["GET"]`
  are checked against the set. So is a call: with `o: Option[Method]`, `val m: Method =
  o.getOrElse("POST")` checks `"POST"`, since the type expected of the call decides its type
  parameters. A `var` of a literal type takes only its values. Where a value of a
  literal type and a literal agree on a type nothing declares, that type is the root.
- **No other value enters without a test.** A `string` given where a `Method` is expected is an error,
  since nothing says which string it is. A `match` or `is` with a type pattern tests it, as `known`
  does above. A literal outside the set is an error listing the set, with the value it most likely
  misspells: `` `"PSOT"` is not `"GET" | "POST"`; did you mean `"POST"`? ``. So is comparing a value of
  the type with such a literal by `==` or `!=`.
- **An alias of a literal type names its queries**: `Method.values` is every value, in the order
  written; `Method.from(s)` an `Option[Method]`, `Method.contains(s)` a `bool`, `Method.admit(s)` `Ok` or
  the reason, and `Method(s)` a conversion that stops the program on any other value.
- **A `match` is covered by the values**, and one left out is named. A pattern for a value outside the
  set never matches, and an arm after every value is taken is unreachable; both are errors. A type
  pattern for part of the set, `m: ("GET" | "POST")`, counts as those values.
- **Beside a ranged or predicate type in a union, a literal is the literal type that names it**: of
  `0 | Percent`, `0` is the `0` and `50` the `Percent`. A pattern `0` there could be either and is an
  error; the type pattern `_: 0` takes both.
- **Among overloads** a literal takes its root first, `f(s: string)` for `f("GET")`, and otherwise the
  literal, ranged or predicate type that admits it. Of two literal types that hold it, the one whose
  values are all the other's is the more specific.
- **A decoder reads a field of a literal type at its root** and answers its error for any other value,
  naming the ones allowed: `` method: the value is not "GET" | "POST" ``. As with a ranged type, that is the
  field itself: a `Vector[Method]` has no decoder, since a collection's elements are not admitted one
  by one.
- Written as a type argument in an expression, a literal is an index, `m["GET"]`; name the type by an
  alias there, `parse[Method](s)`.

## Unions are written, never inferred

Inference never forms a union from values of different types. The branches of an `if` and the arms
of a `match` join as they always have, and two that agree on no type are an error, which now names
the union to declare where both are wanted:

```avin
val x = if ok then 1 else "none"
// error: the branches of this `if` agree on no type: `int` and `string`; to keep either, declare
// the type it yields, such as `int | string`

val y: int | string = if ok then 1 else "none" // each branch becomes the union
val zs: Vector[int | string] = [1, "two", 3] // each element too
val w = (1: int | string)                      // an ascription writes it in place
```

An [ascription](/spec/types/#type-ascription) writes the union where the value stands, as a
declared type does: `(n: int | string)` is the member `n` as the union, and `(u: int)` of a union
`u` is refused, since an ascription never narrows.

The same holds for collection literals, generic calls and lambdas: `[1, "two"]` is an error, and
`pair[T](a: T, b: T)` called as `pair(1, "one")` is an error, not a `pair[int | string]`.

Inference does **carry** a union it is given. A value already of a union type gives it as any type
is given: `val u2 = u` is an `int | string`, `Some(u)` an `Option[int | string]`, and `id(u)` takes
`T = int | string`. Where a union and one of its members meet, they join to the union, as a class
and its superclass join to the superclass: `if c then u else 3` is an `int | string`. So do two
arguments of one type parameter and the elements of a collection literal, whichever is written
first: with `book(n)` a `Result[int, Used | Gone]`, `assertEq(book(3), Err(Used(3)))` compares two
of those, and `[Err(Used(3)), book(3)]` holds two.

A type parameter that is a member of a union in a parameter's type takes what the argument leaves
over once the other members are taken out:

```avin
orText[T](x: T | string) -> string = …

orText(3)          // T = int
orText("a")        // `string` is a member already: T is not decided here, and with nothing else
                   // to decide it the call is an error naming `T`
orText(u)          // u: int | bool | string, so T = int | bool
```

## Making a union value

A value becomes a union value where a union is expected of it, at a single site, as a value becomes
an `Any`: an argument, a binding, an assignment, a field, a result, a part of a tuple written out,
each branch of an `if` or `match` expected to yield the union, each element of a collection literal,
and a field given in [`with { … }`](/spec/declarations/#changing-fields-with). This is the
**injection** of the value into the member it belongs to:

- A value whose type is a member is that member.
- Otherwise it is the one member its type converts to: a `Dog` given to an `Animal | int` is the
  `Animal`, and a `(string, int)` given to `(Any, int) | bool` is the tuple.
- A value that converts to several members is an error naming them, since the program has to say
  which one it means:

  ```avin
  val p: Named | Pet = Parrot("polly")
  // error: a `Parrot` is both a `Named` and a `Pet`, so it could be either member of
  // `Named | Pet`; give it the type you mean first, as in `val n: Named = …`
  ```

- An integer or real literal is its own default type where that is a member (`int`, then `long`
  for a literal too large for `int`; `real`), otherwise the one numeric member it fits; where it
  fits several and its default is none of them, the error names them:
  `val n: byte | long = 3` is an error, and `val m: int | long = 3` is the `int`.
- A [ranged or predicate type](/spec/contracts/#ranged-and-predicate-types) is a member a literal
  may fit too, a `char`, `string` or `bool` one included: it fits where its value lies in the
  type's interval, and a predicate is asked when the program runs. With
  `type Percent = int within 0..100`, `val p: Percent | string = 40` is the `Percent`, `140` there
  is an error naming its interval, and `val q: Percent | long = 40` is one naming both members.
  Only a literal enters such a member of itself: an `int` in a variable is given as `Percent(n)`. A
  [distinct type](/spec/contracts/#distinct-types) takes no literal, in a union as alone.
- `None`, an empty collection literal and `Ok(x)` take their type from the member they are given to,
  where exactly one member is an instance of their type: `val o: Option[int] | string = None` is an
  `Option[int]`.
- A tuple written out takes its parts' types, and [their names](/spec/types/#named-tuples), from the
  member that is a tuple of as many parts, where there is one: with `type Row = (name: string, age:
  int)`, `val r: Row | long = ("Ada", 36)` is a `Row`. One written with names is not matched with a
  member of other names. Where several members fit, or a trait is a member, the tuple's own parts
  decide.
- A union value given where a wider union is expected is the same value in the wider union:
  `int | string` converts to `int | string | bool`.
- A value of another union converts only where each of its members converts to a member of the
  target.

A value already made converts only where it already has the target's layout, as
[`Any`](/spec/types/#any-and-nothing) does: see [representation](#representation). A
`Vector[Dog]` is a `Vector[Dog | Cat]` with no conversion, and a `Vector[int]` is not a
`Vector[int | string]`.

A value only just being made takes the union inside its type from the type expected of it, so nothing
is converted: the expected type decides the type arguments of a call, also where the call yields a
subtype of it, and reaches a lambda or an argument given to an overloaded method:

```avin
val a: Option[int | string] = Some(1)
val b: Iterable[int | string] = ints.map(x -> x)          // `map` makes a `Vector[int | string]`
val c: Vector[int | string] = ints.flatMap(x -> [x, x])   // each vector is one of `int | string`
val d = mixed ++ ints.map(x -> x)                         // for `mixed: Vector[int | string]`
val e = mixed ++ [n, "b"]                                 // so are named values, for `val n = 1`
```

One already made is built again by hand, and the error gives the expression: `xs.map(x -> x)`,
`r.mapErr(e -> e)`, `(t.0, t.1)` for a tuple `t`, `x -> f(x)` for a function `f`, and
`Box[int | string](b.value)` for a data type's value.

**Overloads.** A union parameter accepts every value that injects into it, and an overload whose
parameter is the argument's own type is more specific than one taking a union it belongs to, just as
it is more specific than one taking a trait. A union is more specific than any type its members all
convert to:

```avin
show(n: int) -> string = "int"
show(x: int | string) -> string = "int or string"
show(x: Any) -> string = "any"

show(1)            // int
show("a")          // int or string
show(true)         // any
```

Two unions neither of which converts to the other leave a call ambiguous where the argument fits
both: with `f(x: int | string)` and `f(x: int | bool)`, `f(1)` is an error listing them, and
`f(u)` with `u: int | string` calls the first. A union argument does not choose among overloads of
its members: `width(n: int)` and `width(s: string)` called with an `int | string` is an error, since
overloads are chosen while compiling and the member is known only while running; the message
suggests a `match`.

**References to named functions.** A named function or method written where a function type is
expected whose parameters inject into its union parameters is made at that site as a function that
injects them, as a lambda would be: `val f: (int) -> string = describe` with
`describe(x: int | string)`. So is one whose result becomes the expected function's union, or a
value holding it: `val g: () -> int | string = name` with `name() -> string`, and
`val h: (int) -> Option[int | string] = wrap` with `wrap[T](x: T) -> Option[T]`. One whose result
would have to be built again is not. A function value already made converts only where its layout already
fits, by the variance of [function types](/spec/generics/#variance).

## Subtyping

A union takes part in subtyping by its members:

- **`A <: A | B`**: a member converts to the union.
- **`A | B` converts to `C` exactly when each member does**: `Dog | Cat` is an `Animal`, `int | long`
  an `Any`, and `int | string` a `Display`. A `Percent | Score` of two ranged types over `int` is an
  `int` where one is expected.
- **`A | B` converts to `C | D` exactly when each member converts to a member of `C | D`.**
- **Through generics, variance holds where the layouts agree**, as the
  [variance rules](/spec/generics/#variance) already say for `Any`: where every member of the union
  is a type an `Any` holds without a box (a string, a tuple, a function, a data type, a class, a
  trait or `Any`), the union is laid out as an `Any` is, and a covariant argument converts through it
  with no conversion: `List[Dog] <: List[Dog | Cat]`, `Option[Dog | Cat] <: Option[Animal]`,
  `Result[T, IoError] <: Result[T, IoError | ParseError]`. A union with a member that would need a box
  (a number, a `char`, a `bool`, `unit`) is a value laid out by its tag, so `List[int]` is not a
  `List[int | string]`, nor is a `List[int | string]` a `List[int | string | bool]`. Two such unions
  are laid out alike where they differ only in a [ranged or predicate
  type](/spec/contracts/#ranged-and-predicate-types) and its base, so a `List[Percent | string]` is a
  `List[int | string]`.
- **A type whose own declaration makes a union with its parameter** varies only where that union keeps
  its layout too. With `data D[+T](x: T | long)`, a `D[Percent]` is a `D[int]` and a `D[Dog]` a
  `D[Animal]`, while a `D[string]` is no `D[Any]`: the one holds a `string | long`, a tag and its
  payload, and the other an `Any`, one pointer. With `T | int` a `D[Percent]` is a `D[int]` too,
  since `Percent | int` is `int`, and with `data P[+A, +B](x: A | B)` a `P[int, Dog]` is no
  `P[int, Display]`: it holds an `int | Dog`, and the other a `Display`, which absorbs the `int`. The rule reads every union a value is reached through: in the type's fields
  and parents, in what the methods called through its method table take and answer, and in the generic
  types those name. The error says which union differs and, where it can, the value to build instead. A field or method of a class whose inferred type would be
  the first to bring it such a union is asked to write the type:

```avin
data D[+T](x: T | int)

show(d: D[Any]) -> string = s"${d.x}"

show(d)              // error, for d: D[string]: write `D[Any](d.x)`
show(D[Any](d.x))
```

- **Function types** follow the same terms: `(Dog | Cat) -> int` is a `(Dog) -> int`, and
  `() -> Dog` a `() -> Dog | Cat`; `(int | string) -> int` is not an `(int) -> int` as a value already
  made, though a named function is made into one where it is written, as above.

## Taking a union apart

### match

A `match` on a union value takes it apart by type, and must cover every member. A type pattern
covers a member when every value of the member matches it:

```avin
data Token(text: string)

render(v: int | string | Token) -> string = v match
  n: int -> s"$n"
  s: string -> s
  Token(t) -> t
```

- **Type patterns** test the member, as they test any value: `n: int`, `_: string`.
- **A supertype of a member** covers that member: `a: Animal` on a `Dog | int` covers the `Dog` and
  binds it as an `Animal`.
- **A subtype of a member** covers part of it, by the usual rules for that type: `d: Dog` on an
  `Animal | int` needs another arm for the rest of the animals.
- **A sub-union pattern** covers each member it names and binds the smaller union:
  `x: (int | string) -> …` on an `int | string | bool` leaves the `bool`.
- **Any other pattern applies to the one member it can match.** A literal, a range, a comparison
  pattern, a constructor, a list or sequence pattern, a tuple and an extractor are each checked
  against the member they belong to, and count toward covering that member alone:

  ```avin
  sign(v: int | string) -> string = v match
    n < 0 -> "negative" // the int member
    0 -> "zero"
    _: int -> "positive"
    "" -> "empty" // the string member
    _: string -> "text"
  ```

  A pattern that more than one member could match is an error that names them and suggests a type
  pattern first: `Some(x)` on an `Option[int] | Option[string]` must be written
  `o: Option[int]` and matched again, or `Some(n: int)`.
- **A type pattern that names no member and no type a member could hold** is an error, as a type
  pattern that can never match is on any value:

  ```avin
  v match
    b: bool -> … // error: `bool` is no member of `int | string`, so this pattern can never
    // match
  ```

- **`_` and a bare binding** cover every member; a binding binds the union.

A `match` that leaves members uncovered names each, as a type pattern:

```avin
kind(v: int | string | bool) -> string = v match
  _: int -> "int"
  _: string -> "string"
// error: this `match` does not cover every `int | string | bool` value: missing `_: bool`; add an arm for it, or `_` for the rest
```

Unreachable arms are errors as anywhere: `_: int` after an arm that already covered the int member.
Where a union of reference members holds a value that two arms' types both match (a `Parrot` in a
`Named | Pet`, tested by `n: Named` and then `p: Pet`), the first arm in order takes it, as for any
value; the program cannot tell which member the value was made as, and need not.

A function's [clauses](/spec/declarations/#clauses) take a union parameter apart the same way, each
clause naming a member:

```avin
size(x: int | string) -> int
size(n: int) = n
size(s: string) = s.charCount
```

### is

`x is P` tests a union value against any pattern a `match` arm takes, and binds the names `P` binds
where the test is known to have matched, as [`is`](/spec/operators-and-control-flow/#is) does on any
value:

```avin
lengthOf(v: int | string) -> int
  if v is s: string then return s.charCount
  0
```

The union value itself keeps its type: `if v is _: string then v.charCount` is an error, since `v`
is still an `int | string`; the pattern binds the narrower value to a name of its own.

### Generic members

A `match` in generic code is checked once, where it is written, against the union as written:
`T | int` is two members there, and an arm for each is required. At an instance where the members
come together (`T = int`), each value is matched by the first arm whose pattern it fits, so the arm
for `T` takes every `int` and the arm for `int` is never reached at that instance, which is no error.

At such an instance the union is its one member's type, with that type's layout and nothing of a
union's: `build[T](x: T) -> Vector[T | int] = [x, 7]` at `T = int` makes a `Vector[int]` of plain
`int`s, `T | real` at `T = real` is returned as a `real`, and `T | string` at `T = string` is a
string. A value of it is the same value seen as an `Any`, so `build[int](3)` as an `Any` matches
`Vector[int]`. A union that keeps more than one member at the instance (`T | int | string` at
`T = int`, which is `int | string`) keeps a union's layout, of those members.

## What a union value can do

**Equality and hashing.** Every union compares with `==` and hashes, since every type does
(see [equality](/spec/equality-and-memory/#equality)). Two union values are compared as two `Any`s
holding them would be: values of the same member compare as that member does, by value or by its own
`Eq`, and values of different members are unequal, with the sequence exception `Any` has. The hash is
the member value's own. So `Set[int | string]` holds `1` and `"1"` apart, and an `int | long` holding
`int` 1 is not equal to one holding `long` 1. `a == b` with `a` a union and `b` a member's value
injects `b` first; a `b` that is no member is an error, as comparing two types with no common type is.

**Identity.** `===` is defined where every member is a class or a function type; a union with any
other member may hold a value with no identity, and is an error with the same message
[identity](/spec/equality-and-memory/#identity) gives an `Any`.

**Traits a union conforms to.** A union conforms to a trait when every member does and the trait's
methods take `Self` only as their receiver: no parameter, result or static member of type `Self`.
`Display`, `Debug`, `Hash` and a library's `JsonEncoder` are such traits; a call through one runs the
member's own method. So `println(u)` writes the member as it would write it alone (`3`, `two`),
`debug(u)` its debug form (`"two"`), and a `[T: Display]` takes `T = int | string`. `Eq` takes
`Self` as a parameter, and a union has it by the rule above. `Ord` does not hold: a union has no order
between its members, and sorting a `Vector[int | string]` is an error saying so. `Sendable` holds where
every member is sendable.

**Static members on a union.** A static member is called on the type, with no value to choose a
member by, and a union has no impl of its own, so a static member called on a union runs the
trait's default, with the union for `Self`: a union conforms only where every static member of the
trait, and of the traits it requires, names no `Self` and has a default. A static member with none
is named in the error, as one naming `Self` is. An impl's own `static lazy val` is its type's, and a
union reads none.

```avin run
trait Enc
  enc() -> string
  static kind() -> string = "any"

impl Enc for int
  enc() -> string = "i"
  static kind() -> string = "int"

impl Enc for string
  enc() -> string = "s"

show[A: Enc](a: A) -> string = a.enc() + A.kind()

main()
  val u: int | string = 3
  println(show(u))
  println(show(4))
```

```text output
iany
iint
```

**Walking the member types.** `walkMembers[A](visitor)`, a function of the core library, reaches the
members of a union where there is no value: it calls the visitor's `member[M]()` once for each member
type, compiled at that type, each call taking the visitor the one before returned, and the last one
returned is the answer. It is what the default of a static member is written with, where a union's
answer is made from its members':

```avin run
trait Schema
  static schema() -> string =
    val members = walkMembers[Self](Choices([])).items
    if members.isEmpty then "any" else members.mkString(" or ")

data Choices(items: Vector[string])

impl Choices
  member[M: Schema]() -> Choices = Choices(items :+ M.schema())

type Percent = int within 0..100

impl Schema for int
  static schema() -> string = "integer"

impl Schema for string
  static schema() -> string = "text"

impl Schema for bool

schemaOf[A: Schema]() -> string = A.schema()

data Limits(items: Vector[string])

impl Limits
  member[M]() -> Limits =
    Limits(items :+ typeOf[M]().interval().map(i -> i.text()).getOrElse("any"))

main()
  println(schemaOf[string | int]())
  println(schemaOf[bool]())
  println(walkMembers[Percent | string](Limits([])).items)
```

```text output
integer or text
any
[0..100, any]
```

- The visitor's type declares `member[M: Bound]() -> Self`, with one type parameter and no
  parameters; a visitor without it, or whose `member` answers another type, is an error at the call.
  `walkMembers` is called by name and is not a value.
- `A` must meet the bound of `M`, and then every member does, since a union conforms only where each of
  its members does. So `Self` in a trait's default meets the trait, and a parameter its own bounds.
- `A` is written, and in generic code is the type of the instance compiled, as for
  [`typeOf`](/spec/derivation/#which-instance-typeof).
- Members are those of the normal form, so a nested union is flat and a member another absorbs is not
  visited, in one order, fixed by their names, whatever order the union is written in: `int` before
  `string` in `string | int`. A ranged,
  predicate or literal member is itself, with its limits and values.
- **A type that is no union has no members**: `member` is not called and the visitor comes back as it
  was given. A default asks so whether it runs for a union, and one that walks `Self` never calls
  itself for a type taking the default.

**Member calls.** `u.m(args)` on a union is looked up where it would be on the members' join, the
type the branches of an `if` yielding each member agree on, and in the traits the union conforms to:

```avin
pet(a: Dog | Cat) -> string = a.name()        // Dog and Cat join to Animal, which has `name`
shown(v: int | string) -> string = v.toString     // Display
v.charCount
// error: `int | string` has no member `charCount`: its members share no type that has one; take it
// apart with a `match` or `is` first
```

A name found on more than one of those types is an error that names them. A trait with type
parameters counts through the one instance every member holds: `Vector[int] | List[int]` has
`Seq[int]`'s `size` and `map`. What is found is called, named as a value, or, for a field of the join
class, read, with the union seen as that type, as an `Any` holding its member is.

**Derivations.** A data type or class with a union field derives `Eq`, `Hash`, `Display` and `Debug`
as with any field. `derives Ord` is an error naming the field, as for any field type without `Ord`. A
[derive template](/spec/derivation/#derive-templates) sees a union field as a field of that type, and
needs the union to meet its bound, as above.

## Errors and `?`

A function may declare a union of errors, and [`?`](/spec/errors/#the--operator) passes each kind on
without a wrapper type:

```avin
load(path: string) -> Result[Config, IoError | ParseError]
  val text = readText(path)? // Result[string, IoError]
  val doc = parseDocument(text)? // Result[Document, ParseError]
  configOf(doc) // Result[Config, ParseError], converted as a result
```

On `Err(e)`, with `e` of type `E` and the enclosing function yielding errors of `F`:

1. **Where `E` converts to `F`, `e` is passed on as an `F`.** This is the existing rule's "`E` is an
   `F`", widened to the conversions above: `E` a member of the union `F`, a subtype of a member, or
   itself a union every member of which converts to a member of `F` (a `Result[_, IoError | ParseError]`
   inside a function yielding `IoError | ParseError | Invalid`).
2. **Otherwise, where `F` is a union, the one member of `F` that implements `From[E]`** makes the
   error passed on: with `F = ConfigError | NetError` and `impl From[IoError] for ConfigError`, an
   `IoError` becomes a `ConfigError`. Two members implementing it is an error naming both.
3. **Otherwise, where `E` is a union, each member of `E` is converted on its own** by rules 1 and 2
   and the existing `From` rule, and the error names each member with no conversion:
   `Result[_, IoError | ParseError]` inside a function yielding `ConfigError`, which implements
   `From[IoError]` and `From[ParseError]`, converts each kind through its own `from`; inside one
   yielding `ConfigError | Invalid`, each kind becomes a `ConfigError` by rule 2.
4. **Otherwise the existing rule applies**: `F.from(e)` through `F`'s `From[E]`.

```avin
fetch(url: Url) -> Result[Page, NetError]

load(path: string) -> Result[Config, IoError | ParseError]
  val page = fetch(url)?
// error: `?` cannot pass on a `NetError` from a function whose errors are `IoError | ParseError`:
// it is no member of the union, and no member implements `From[NetError]`
```

A union has no `impl`, so it never implements `From` itself: an error union is widened by naming the
new member in the result type, not by writing a conversion.

A `Result` already made converts to a wider error union with no conversion where both are laid out
as an `Any` is (every error a data type or a class, which is the common case): a
`Result[T, IoError]` returned from a function yielding `Result[T, IoError | ParseError]` is that
result. Where an error member is a number or another scalar, the result is rebuilt by
`r.mapErr(e -> e)`, whose lambda's result injects.

The function's error union is the one its result type declares; `?` never adds a member to it. A
function whose result type is inferred cannot use `?`, as before.

## Representation

A union is an anonymous tagged sum, and how it is laid out is the compiler's choice, invisible except
in cost. The layout is decided by the type alone, before any optimization, so a program behaves the
same at `-O0` and `-O2`:

- **Every member a type an `Any` holds without a box** (strings, tuples, functions, data types,
  classes, traits, `Any`): the union is one pointer, laid out exactly as an `Any` holding the member.
  The tag is the object's header, which names its exact type, so injecting a value costs what
  converting it to an `Any` costs, a `match` is the type tests it would be on an `Any`, and such a
  union nests in covariant containers with no conversion.
- **Any member a scalar** (a number, `char`, `bool`, `unit`): the union is a value of a tag and a
  payload. The tag says which scalar member it holds, or that it holds a reference, whose header then
  names its type. The scalar's bits and the reference are kept in slots of their own, so the
  collector's roots stay exact: the reference slot holds a pointer or nothing, never a number. A
  union of scalars alone has no reference slot. Injecting a scalar writes the tag and the bits, and
  allocates nothing; neither does passing the union, returning it, matching it, comparing it with
  `==`, hashing it or showing it, each of which reads the tag. Seen as an `Any` or as a trait, a
  scalar member is boxed there, as any scalar is.
- **A type at a union is a type of its own, however its values are laid out.** A `Box[Dog | Cat]` and a
  `Box[Any]` hold the same words, and each object keeps the type it was made as: what a value of it does
  when seen as a trait is what the impls say of a `Box[Dog | Cat]`, a type pattern on an `Any` tells it
  from a `Box[Bird]` and, where the parameter is invariant, from a `Box[Any]`, and a `Box[Dog]` seen as
  a `Box[Dog | Cat]` stays a `Box[Dog]`. `==`, the hash and a map's keys compare the two as one type.
- The tag numbering is fixed by the normal form, not by the order written, so `int | string` and
  `string | int` are one layout. A ranged or predicate member is numbered as its base would be, so
  `Percent | long` and `int | long` are one layout too.
- An integer member wider than 64 bits does not fit the bits slot: the union keeps it boxed in its
  reference slot, as it keeps a reference, so `i128 | int` has a reference slot and injecting an
  `i128` allocates its box. Every bit of it is kept.
- Wherever a union with a scalar member is stored, it is stored as its slots: a field of a data
  type, a class or a tuple, an element of an `Array` (and so of a `Vector`, a `Buffer` or a map), a
  closure's captures, a captured `var`, a module-level value and an actor's message. Storing one and
  reading it back allocates nothing, and the collector traces its reference slot and never the tag
  or the bits. The one exception is `Atomic`, whose value is one word its operations read and write
  indivisibly: an `Atomic` of such a union holds a reference to an object of its slots.
- Generic code is compiled per instance, as all generic code is, so `Vector[T | int]` at `T = string`
  stores `string | int` values in the vector's own elements, unboxed, and at `T = int` stores `int`s.
- A union in a heap field, an array element or a module-level `var` is several words, so, as with
  an integer wider than 64 bits, a racing read may combine the words of two writes (see
  [threads](/spec/threads/)). It still reads as a value of one of the members: the tag is believed
  to name a reference only beside a reference, so a racing read never gives a reference that no
  write stored.

## What is refused

- **A union is never inferred** (above).
- **No `impl` names a union**, and no extension: an `impl` names a declared type.
  `` impl Display for int | string `` is an error: `` an `impl` names a declared type, and
  `int | string` is a union; declare a data type to give it methods ``. An alias of a union is
  refused the same way, as any alias is.
- **A union is no parent**: a class or trait cannot list `A | B` after `:`: `` a union is no parent:
  a class or trait lists a class and traits after `:`, and `A | B` is a union ``.
- **A union is no bound**: `[T: A | B]` is an error, since a bound is a trait: `` a bound is a trait
  or a class, and `A | B` is a union ``; `[T >: A | B]`, a lower bound, is a type and is allowed.
- **A union does not cross a binding.** A parameter, result or field of an `@sysl` or `@c`
  declaration, or of a mirror, may not be a union: `` `int | string` cannot cross a binding: a union
  has no Sysl or C type; bind one function per member, or pass a data type ``.
- **A field path does not go through a union** in `with { … }`: with `v: A | B`, `p with { v.x = 1 }`
  is an error saying `v` is a union, to be taken apart with a `match` first. Replacing the whole field,
  `p with { v = 1 }`, injects as any value does.
- **No member is reached without a test**: there is no cast, and a union is not callable as a
  function (`` a union is not called: `((int) -> int) | string` may hold a value that is no function;
  take it apart with a `match` first ``), constructed, or used as a companion.
- **`derives` and annotations** have nowhere to go on a union: it is not declared, and an alias takes
  none.
- **Intersection types** (`A & B`) are not part of Avin.
