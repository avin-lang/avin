---
title: Equality, identity and memory
summary: Typed equality, identity only where it exists, Display and Debug, and the garbage-collected heap.
weight: 15
---

## Equality

Every value can be compared with `==` and hashed, so any value can be a key in a `Map` or an
element of a `Set`. `!=` is the negation.

- Built-in types, strings, tuples and `data` types compare and hash by value, structurally.
- Collections compare by contents when their elements do. This includes `Array` and `Buffer`: two
  arrays are equal when they have the same length and equal elements in order, and `===` compares
  their identities.
- Class instances, `object`s and closures compare and hash by identity, which always agree, unless
  the class implements or derives `Eq`. `class Point(x: int, y: int) derives Eq, Hash` compares and
  hashes by its fields.

`a == b` requires `a` and `b` to have a common type: comparing an `int` with a `string` is a compile
error, not `false`. Where the common type is `Any` or a trait, the comparison is decided at run time
by the values' own types, and values of different types are unequal, except that sequences are
equal when their elements are equal in order whatever their classes (`Any` holding `[1, 2]` equals a
`List(1, 2)`), with hashes that agree. An array compares as a sequence, by its contents, as
elsewhere in Avin.

`==` is `Eq`'s `equals(other: Self) -> bool` and the hash is `Hash`'s `hash -> long`. Every type
conforms to both without declaring it, so `[K: Eq & Hash]` admits any key type, and `x.equals(y)`
and `x.hash` may be called on any value. A type that implements `Eq` in an impl, or in a class's
header, compares by its own `equals` wherever it is compared: written directly, through a bound, as a
field of a data value or a part of a tuple, and as an `Any`.

Equal values must have equal hashes. `derives Eq, Hash` gives both from the same fields, so they
agree. A class that implements one of `==` and the hash by hand must implement the other, and keeping
the two consistent is then its author's responsibility. `Ord` is never derived implicitly;
`derives Ord` orders lexicographically by field, and by variant declaration order; its `compare` is
-1, 0 or 1.

A class derives from its constructor parameters, whether plain, `val` or `var`, in the order they are
written; fields its body declares take no part. It derives `Eq` and `Hash` together, and `Ord` only
beside an `Eq` by the same fields. A data type derives from each variant's fields, and already
compares and hashes by them, so `derives Eq, Hash` on it changes nothing. Each field's type must
implement what is derived from it: `class Ranked(p: Plain) derives Eq, Hash, Ord` is an error naming
`p` when `Plain` has no `Ord`. A generic type's derived `Ord`, `Display` and `Debug`, a data type's
or a class's, hold where the fields have the trait at the type arguments: `data Pair[A, B](a: A, b: B)
derives Display` displays a `Pair[int, string]`, and a `Pair[Plain, int]` is still made but does not
display. A type parameter no field needs the trait of [is not asked for
it](/spec/derivation/#derives-with-a-library-trait): `data Id[S](n: long) derives Ord` orders an
`Id[Plain]`.

**`compare` is a total order, `real`'s too.** It orders the reals by value with **NaN after every
other, the infinity included, and equal to itself**, whatever its sign and payload; `-0.0` and `0.0`
are equal, as `==` has them and their hash agrees. `Ord`'s methods `less`, `lessOrEqual`, `greater` and
`greaterOrEqual` go by it, and so do `<`, `<=`, `>` and `>=` in generic code, on values whose type is a
type parameter: `a <= b or b <= a` holds for any two values of a `T: Ord`.

**Between two values written as `real`s the operators are IEEE 754's instead**, or as a distinct type
of `real`: `<`, `<=`, `>` and `>=` are false where either side is NaN. That is the one difference
between the two, and only a NaN shows it. `==` has no such pair of meanings: a NaN equals nothing,
itself included, on a `real`, by `equals` and through a `T: Eq` alike, so in generic code `a <= b and
a >= b` holds for two NaNs where `a == b` does not; ask `a.compare(b) == 0`.

What puts values in order goes by `compare`, and so works with a NaN among them:

- the sorts put NaN last, a descending one first; `search` finds it there; a priority queue takes it
  out first;
- a `TreeMap` or a `TreeSet` holds one NaN, its greatest key. A `HashMap` or a `HashSet` finds keys by
  `==`, so a NaN put in one is never found again and a second is one more: keys that may be NaN want
  the sorted kind;
- `maxBy` and `minBy` compare keys by `compare`, so a NaN key is the greatest, and the least only where
  every key is NaN;
- a tuple, an `Option`, a sequence, a `Reverse` and a type that derives `Ord` compare what they hold by
  `compare`, and their own operators follow: `(real.NaN, 1) < (real.NaN, 2)`, while `==` on them is
  still false, their parts not being equal.

`max` and `min` are arithmetic, as `math.max` is: NaN where any value is NaN, wherever it stands,
whether written `a max b`, `max(a, b, c)` or `xs.max`. `x.clamp(low, high)` leaves a NaN `x` as it is,
traps on a NaN `low`, which orders after every other `high`, and takes a NaN `high` for no upper bound.

```text
val xs = [2.0, real.NaN, 1.0]
xs.sorted                          // [1, 2, NaN]
xs.max                             // NaN
real.NaN.compare(1.0)              // 1
real.NaN < 1.0 or real.NaN >= 1.0  // false

atLeast[T: Ord](a: T, b: T) -> bool = a >= b
atLeast(real.NaN, 1.0)             // true
```

All five derivations are [derive templates](/spec/derivation/#the-built-in-derivations) in the core
library, written against the type's shape as any library's are; what is the language's own is only
when they apply.

## Identity

`a === b` is reference identity, and `!==` its negation. It is defined only where its answer is: at
least one side's type must be a reference type that cannot hold a value type, that is a class (an
`object`, an array and a buffer among them), a function type, or a type parameter bounded by a
class. The other side may then be:

- the same type, or a sub- or superclass of the class;
- a trait the class conforms to: `elements === self`, with `elements: Iterable[T]`, asks whether a
  buffer was given itself;
- an `Any`, or a type parameter with no class bound.

A value type on the other side, boxed as an `Any` or a trait's value, is never the object of a class,
so the answer is `false` whatever the compiler did with the value: `x === obj` with `x: Any` holding
`4` is `false`.

`===` is a compile error on a value type (a built-in type, a string, a tuple, a `data` type, an
`Option` among them), since a value type has no identity to compare. It is also an error when
neither side is such a reference, with both sides traits, `Any`s or type parameters that may hold a
value type: whether two equal values are one object is the compiler's choice, so `f(Tile(2),
Tile(2))` and `f(3, 3)` with `f(a: Shape, b: Shape) = a === b` would answer differently for no
reason the program can see. The message suggests `==`, or a class type for one side.

## Display and Debug

Text rendering comes from two traits. `Display` is the human form, used by `println`,
interpolation and `toString`. `Debug` is the diagnostic form, used by `debug(x)`, where strings are
quoted and escaped. Both render into a `Writer` with a `FormatSpec`, so formatting a value needs no
intermediate string. `data` types and tuples derive both; classes declare them. Nothing has a default
that prints an address.

A tuple is also an `Ord` where each of its parts is, at every arity: part by part, the first part
that differs deciding, so later parts break ties. `(1, "b") < (2, "a")`, and `(1, 2) < (1, 3)`.
`bool` is `Ord` with `false` before `true`, operators included, so `tasks.sortBy(t -> (t.done,
t.id))` puts the open tasks first; `unit` has no order, so a tuple holding one has none. `List` and `ArraySeq` are `Ord`
where their elements are, element by element with a prefix before the longer sequence, and
`Reverse[T]` is `Ord` with the order of `T` turned round ([collections](collections.md#sorting)).

A `data` type has both without asking, wherever its fields have them: `println(Some(3))` writes
`Some(3)`, and `assertEq(Some(3), Some(3))` needs nothing written. `derives Display, Debug` on a data
type is allowed and means the same. An impl of the type's own replaces the automatic one: `impl
Display for Money` gives `Money` its own `Display` while its `Debug` stays the derived one, and `List`,
`Map` and `Set` keep their literal forms this way. A field without the trait leaves the type without
it rather than being an error: `data Wrapper(p: Plain)` is made, compared and matched, and only a use
that needs its `Display`, a hole of an interpolated string or a `[T: Display]` bound, is rejected,
naming the field. `println` needs none, since it takes [any value](/spec/strings-and-formatting/), and
shows such a value with its fields all the same, each by the type it has, so only the field without a
`Display` is its type's name:

```avin run
class Light(watts: int)

data Room(name: string, size: int, light: Light)

main() = println(Room("hall", 12, Light(60)))
```

```text output
Room(hall, 12, Light)
```

A program that never shows a value compiles
none of this code; it makes only each type's shape, before `main`.

A derived `Display` writes the type's or variant's name and its fields in parentheses, separated by
`, `, each in its own `Display` form: `Point(1, 2)`, `Named(ada, Point(1, 2))`. A variant without
fields is its bare name, `Empty`, and so is a class without constructor parameters. A derived `Debug` has the same shape with each field's `Debug`
form, so strings and chars inside are quoted and escaped: `Named("ada", Point(1, 2))`. A field width
in the `FormatSpec` pads the whole rendering; the fields themselves are written without one. Derived
on a generic type, either holds where the fields have the trait at the type arguments: `data Box[T](item:
T)` displays a `Box[int]`, and a `Box` of a type without `Display` does not display. A parameter
that no field's `Display` needs is not asked for one: with `data Door[S](name: string)`, where `S`
only says what state a door is in, every `Door[S]` displays, `Door(front)`, inside a function
generic over `S` too, and so does a `data House[S](doors: List[Door[S]])`. The parameter is no part
of what is shown, nor of what `==` compares, though doors of two states are two types.

A collection displays as its elements in brackets, separated by `, `, each in its own `Display` form:
an `Array[int]` or a `List[int]` as `[1, 2, 3]`, an empty one as `[]`, nested ones as `[[1], [2,
3]]`. Its `Debug` has the same shape with each element's `Debug` form, `["a", "b"]`. A field width
pads the whole. A collection displays only when its elements do.

## Values and references

| Kind | Examples | Identity | Representation |
| --- | --- | --- | --- |
| Value | `int`, `real`, `char`, `bool`, `string`, `unit`, tuples, `data` | No | Chosen by the compiler: in registers or inline, or on the heap for recursive or large `data`. The program cannot tell which. |
| Reference | class instances, `object`s, `Array`, `Buffer`, closures, boxes | Yes | A pointer to a heap object whose header names its exact type |

Because `data` values are immutable and have no identity, sharing, copying, inlining and boxing them
all give the same observable behaviour, so the compiler is free to choose among them. A small `data`
value or an option of a scalar that a function answers with is no object where the caller takes it
apart at once, as with a `match`, a `?` or `getOrElse`; where the call goes through a trait or a
function value, or the caller keeps the value, it is one.

A `data` type that has no type parameters and is no function type, and whose one constructor has one field, a scalar of one machine
word such as `Date`'s `int` or `Duration`'s `long`, is that word wherever its values are kept or
handed on: a field, an array's element, a capture, a module-level value, a parameter, a result. An
object is made where a value becomes an `Any`, a trait's value or a member of a union, each time it
does. Where a program could see such a type inside another value as something else, as a
`Vector[Date]` taken as a `Vector[Any]`, that type's values are objects throughout that program.

## The heap

Reference types, and value types the compiler places on the heap, are managed by a precise, nonmoving
tracing collector: Sysl's `sh.sysl.gc`, shared with Slate. There is no manual freeing and no
reference counting in Avin code.

- The compiler emits precise roots for every live reference, including temporaries and captured
  variables, through a shadow stack. A conservative scan is never needed.
- Collection happens at allocation when the heap is under pressure. The heap grows within a
  configured limit.
- Garbage collection is never the only way a scarce resource is released. Files, sockets and Sysl
  handles have an explicit `close()`, and a finalizer is only a safety net.

## Closures

A lambda or local function that captures variables is a heap object holding its environment.
Immutable captures are copied in; a captured `var` is shared, so the closure and the enclosing scope
see the same variable. A closure that does not escape may be allocated on the stack. That is an
optimization with no visible difference.
