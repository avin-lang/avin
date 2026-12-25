---
title: Types
summary: Built-in types, numbers, strings, unit, tuples, functions, and the top and bottom types.
weight: 12
---

## Built-in types

Built-in type names are lowercase and belong to the language itself: they have no module path and
cannot be shadowed by an import. In a pattern each is a
[type pattern](/spec/operators-and-control-flow/#match) by itself, `x is int`, so none names a
local, a parameter or a field. Their methods are defined in the core standard library with
ordinary `impl` blocks.

| Type | Meaning |
| --- | --- |
| `int` | Alias of `i32` |
| `long` | Alias of `i64`; `int` and `long` are the only integer aliases |
| `iN` | Signed integer of exactly N bits, 1 ≤ N ≤ LLVM's limit (`i8`, `i64`, `i128`, `i257`, …) |
| `byte` | An octet, 0–255: the unit of binary data |
| `real` | IEEE-754 binary64. There is no single-precision type |
| `char` | A Unicode scalar value (U+0000–U+10FFFF, excluding surrogates) |
| `bool` | `true` or `false` |
| `string` | Immutable UTF-8 text |
| `unit` | One value, written `()` |

All other types — user types, library types, collections — are PascalCase by convention.

## Integers

Arithmetic keeps the operand width: `i8 + i8` is `i8`. Mixed widths need an explicit conversion
(`long(x)`); there is no implicit widening. Diagnostics name `i32` and `i64` by their aliases, and
an operation or comparison on two number types names the conversion that joins them, pointing at
the operand to convert: ``error: `*` needs two values of one type, not long and int; write
`long(n)` `` (an integer converts to the wider integer or to `real`, a byte to the other side's
type; a compound assignment's target keeps its type, so there the value converts to it). A literal takes its width from context (an annotation,
a parameter, the other operand, the other branches of an `if` or elements of a collection literal) and defaults to `int`; a literal that does not fit is a compile error.
Where a `real` is expected, an integer literal is that real (`x * 2`), provided it is exact: its
magnitude is at most 2^53.

**Writing a number.** An integer literal is decimal, or in the base its prefix names, wherever an
integer literal may stand, a pattern included:

| Written | Base |
|---|---|
| `42`, `1_000_000` | decimal; a leading zero changes nothing, so `010` is ten |
| `0xff`, `0xFFFF_0000` | hexadecimal |
| `0o755` | octal |
| `0b1010`, `0b1111_0000` | binary |

The prefix's letter and the hexadecimal digits may be in either case. A literal in any base is the
number it writes, not a pattern of bits: `0xffff_ffff` is 4294967295 and does not fit an `int`. A
decimal literal has a fraction, an exponent or both (`1.5`, `1e3`, `2.5E-3`), is always in base ten,
and is a `real` unless the context makes it [another type](#decimals-meet-a-type-that-takes-them). A
point has a digit on each side, so one half is `0.5`. In any number an `_` may stand between two
digits, and nowhere else. A sign is no part of the literal: `-5` is the operator `-` and `5`.

Conversions: widening sign-extends; narrowing traps when the value does not fit the narrower width
(with `n` as `300`, `i8(n)` traps), and `i8.wrap(300)` is the explicit wrapping form, which keeps the low
bits (`44`); real-to-integer
truncates toward zero and traps on NaN, on an infinity and on a value whose truncation the width does
not hold (`int(2147483647.9)` is `2147483647`), and a real
has no `wrap` form; `char(n)` traps on a value that
is not a Unicode scalar. **A conversion of a literal that could only trap is a compile error**, as a
literal out of its type's range is: `i8(300)`, `byte(-1)`, `int(2147483648.0)`, `char(0xd800)`. Conversions are written as a call of the target type, and these exist: between
any two integer types; integers and `real` in both directions; an integer or `byte` to `byte` and
`char`; `byte` and `char` to any integer type; `byte` to `real`. A conversion to the same type is
allowed and does nothing. Named without a call where a function is expected, a conversion is the
function that converts, taking what is expected there: `marks.map(long)` is `marks.map(m -> long(m))`,
and `xs.map(i8.wrap)` keeps low bits. So are a type parameter bounded by `Integer` and a
[ranged, predicate or distinct type](/spec/contracts/#ranged-and-predicate-types), and an opaque type
in its own module. Where no function type is expected, `val f = long`, the name is a type's and no
value.

**Limits.** Every integer type has its least and greatest value as constants, `MinValue` and `MaxValue`:
`int.MaxValue`, `long.MinValue`, `i8.MaxValue`, `i1.MinValue`, `i257.MaxValue`, and `byte.MaxValue` (255)
and `byte.MinValue` (0). `char.MaxValue` is U+10FFFF and `char.MinValue` U+0000. `real` has `MaxValue`
(the greatest finite value), `MinValue` (the least, its negation), `MinPositiveValue` (the least positive
value, subnormal), `PositiveInfinity`, `NegativeInfinity` and `NaN`. They are written on the type, are
folded at compile time, and have the type they are written on; a type parameter bounded by `Integer`
has `MinValue` and `MaxValue` too, folded at each instance's width ([generics](/spec/generics/)). Any other name written on one of these
types is an error.

**Arithmetic that overflows traps.** `+`, `-`, `*`, unary `-`, `++` and `--` trap when the
mathematical result does not fit the width, and so does `/` for the one quotient that cannot fit
(`MIN / -1`), and `div` for the same one. `rem` and `mod` never overflow: `MIN rem -1` and
`MIN mod -1` are `0`. Division and remainder by zero trap. Code that
wants other behaviour says so with an operator: `+%`, `-%` and `*%` wrap, and `+|`, `-|` and `*|`
saturate at the bounds. `a.addOption(b)`, `a.subtractOption(b)` and `a.multiplyOption(b)`, on every
integer type, answer `Some` of the result, or `None` where the operator would trap: for numbers from
outside the program. Shifts never trap; a count at least as large as the width, or a negative
count, shifts every bit out (`>>` keeps the sign, so `-1 >> 40` is `-1`).

Integers are signed; there are no unsigned integer types. Binary data uses `byte`, and code that
treats an integer's bits as unsigned shifts them right with `>>>`, which brings zeros in at the top
(`-1 >>> 28` is `15` on an `int`; see [operators](/spec/operators-and-control-flow/#operators)).

The integer types are one family, `iN` for every width from `i1` to `i8388608`, and the closed core
trait `Integer` has exactly them as members (`byte` is not one). The core library implements its
traits once for the whole family, so every width compares, orders, prints in decimal and debugs
alike, and meets a bound such as `Ord` or `Display` as `int` does; a parameter bounded by `Integer`
has every integer operation and conversion, and a module implements a trait of its own for the whole
family with one impl, `impl[N: Integer] Enc for N` ([Bounds](generics.md#bounds)). The integers and `real`
together are the numbers, the members of the core trait `Numeric`, which `Integer` requires: a
parameter bounded by it has the arithmetic, the ordering and `toReal`. Every number is a
commutative ring, which `Numeric` requires; the integers are Euclidean rings and `real` a field
([Algebraic structures](generics.md#algebraic-structures)). A value that fits in a
`long` renders through it, at no cost for widths up to 64 bits; a wider one renders in chunks of
eighteen digits.

**Integer methods.** Every integer type has these methods, from one impl for the whole family, each
working at the width it is called at (an `i8` stays an `i8`) and trapping, as arithmetic does, when
a result does not fit:

| Method | Result |
| --- | --- |
| `abs` | The magnitude; traps for `MinValue`, whose magnitude does not fit |
| `sign` | `-1`, `0` or `1`, as an `int` at every width |
| `pow(n)` | The number to the power `n`, an `int`; `x.pow(0)` is `1`, `0.pow(0)` included. Traps when the result does not fit and when `n` is negative |
| `gcd(o)` | The greatest common divisor, never negative; `0.gcd(0)` is `0`. Traps only when it is `MinValue`'s magnitude, as in `MinValue.gcd(0)` |
| `lcm(o)` | The least positive common multiple, `0` when either is `0`; traps when it does not fit |
| `divides(o)` | Whether the number divides `o`, leaving no remainder: `2.divides(n)` is whether `n` is even. `0.divides(0)` is `true` and `0.divides(n)` is `false` for any other `n`; it never traps, `MinValue` and `-1` included |
| `isMultipleOf(o)` | Whether the number is a multiple of `o`, as `o.divides(self)` is: `0` is a multiple of every number, and no other number is a multiple of `0`; it never traps |
| `isEven`, `isOdd` | Whether the number is a multiple of two, and whether it is not |
| `bitCount` | The number of one bits of the two's-complement form at the width: `(-1).bitCount` is `32` for an `int` |
| `leadingZeros`, `trailingZeros` | The zero bits above the highest one and below the lowest one, an `int`; the width for zero. `leadingZeros` is `0` for a negative number |
| `isPowerOfTwo` | Whether the number is `1`, `2`, `4`, and so on; never for zero or a negative number |
| `toRadix(r)` | The digits in radix `r` from 2 to 36, lower case, with a `-` for a negative number and no prefix, as `f"%x"` and `f"%b"` write them; any other radix traps |
| `toInt`, `toLong` | The number as an `int` or a `long`, exactly `int(n)` and `long(n)`: trapping when it does not fit |
| `toReal` | The number as a `real`, exactly `real(n)`; it is `Numeric`'s, so generic code has it too |

The bitwise operators `&`, `|`, `^` and the shifts also work on a type parameter bounded by
`Integer`, as the machine's operators at each width, with both operands of one type: `x >> T(1)`.
The methods above are not members of `Integer`, so generic code cannot call them on a `T`.

## BigInt

`BigInt`, a class of the core library, is a whole number of any size: it holds as many digits as
its value needs, so its arithmetic never overflows. It is not a member of `Integer`, whose widths are
fixed, but it is a number, an ordered value and a key: it implements `Numeric` (the five operators,
unary `-`, `Ord`, `Display`, `Debug`, `BigInt.zero`, `BigInt.one` and `toReal`), `Eq` and `Hash`
by value, and it is a Euclidean ring, as the integers are.

```avin
var f: BigInt = 1
for i in 2..100 do f *= i
println(f)                              // 100!, all 158 digits
println(f rem 1000 == 0)                  // true
println(f"${BigInt(2).pow(100)}%,d")     // 1,267,650,600,228,229,401,496,703,205,376
val big: BigInt = 123456789012345678901234567890
println(big * 2 + 1)                    // 246913578024691357802469135781
println(BigInt("ff", 16) + 1)           // 256
println(BigInt.parse("12x"))            // None
```

- **Making one.** A `BigInt` takes integers by [`FromInteger`](#integers-meet-a-type-that-takes-them):
  where one is expected, an integer literal of any size and base is that `BigInt`
  (`val big: BigInt = 123456789012345678901234567890`, `val m: BigInt = 0xffffffffffffffffffffffff`),
  and an integer of any width beside one under an operator is converted to one. `BigInt(n)` takes an
  integer of any width or an integer literal of any size, `BigInt(123456789012345678901234567890)`;
  a decimal literal or a `real` there is an error, the second naming its conversion.
  `BigInt(text)` reads decimal and `BigInt(text, radix)` digits of base 2 to
  36 (`0` to `9`, then `a` to `z` in either case), each after an optional `-` or `+`, with at least
  one digit and nothing else: no white space, separators, prefix or exponent. Text that is not that
  traps, as `toLong` does; `BigInt.parse(text)` and `BigInt.parse(text, radix)` answer `None`
  instead. A radix outside 2 to 36 traps under both, being the caller's mistake. `-0` is zero, and
  zero has no sign.
- **Arithmetic is exact.** `+`, `-`, `*` and unary `-` never trap, between two `BigInt`s or a
  `BigInt` and an integer on either side: `f * i`, `i * f`, `f - 1`, `f /= n`. The comparisons and
  `==` take an integer on either side too, chains included: `f == 0`, `0 < f < limit`. The bitwise,
  shift, wrapping and saturating operators are the integers' alone. `/` rounds towards zero and `rem`
  takes the dividend's sign, as on the integer types; `div` rounds towards negative infinity and
  `mod` takes the divisor's sign, and `divRem(o)` gives `(self / o, self rem o)` from one division. A
  zero divisor traps under every one of them.
- **Divisibility.** `divides(o)`, `isMultipleOf(o)`, `isEven` and `isOdd` answer as on the integer
  types, and never trap.
- **Methods.** `isZero`; `sign`, `abs`, `pow(n)`, `gcd(o)`, `lcm(o)` and `toRadix(r)` as the integer
  types have them, except that nothing overflows: `pow` traps only for a negative `n`, and `gcd` and
  `lcm` never. `toLong` and `toInt` give the value as that type and trap when it does not fit, with
  `value out of range for long` (or `int`); `toLongOption` and `toIntOption` answer `None` instead.
  `toReal` is the nearest `real`, a tie going to the even one, and an infinity of the number's sign
  past the greatest finite `real`.
- **Text.** A `BigInt` displays as an integer does, in decimal with a `-` when negative, and its
  `Debug` form is the same. The integer conversions `%d`, `%i`, `%x`, `%X`, `%o` and `%b` take it
  with every flag, width and precision, laying it out exactly as they lay out a `long` of the same
  value; like every number it is refused under `%s`, `%f` and `%c`.
- **Representation.** The magnitude is held in limbs of nine decimal digits, least significant first,
  never written once made, so a `BigInt` is an immutable value that may be shared freely. Decimal
  text is read and written a limb at a time; other bases go through division by a power of the radix.
  Multiplication and division are the schoolbook algorithms, quadratic in the number of limbs.
- **Identities.** `BigInt.zero` and `BigInt.one` are `Add`'s and `Mul`'s static members, named
  without `()` as every type's are; `val z: BigInt = 0` is the same value.

### Integers meet a type that takes them

A type that implements the core trait `FromInteger` takes integers, of every width and without loss.
`BigInt` and `Rational` are the library's; a program's own number type joins by implementing it:

```avin
trait FromInteger
  static fromInteger[N: Integer](n: N) -> Self
```

- **A literal where one is expected is its value**, wherever a type is expected: an annotation, an
  argument, a default, a result, a branch of an `if`, a collection literal's element, and the other
  operand of an operator. The literal may be of any size and in any base, with separators; it is
  passed to `fromInteger` as a `long` where it fits one, and otherwise as the narrowest wider
  integer that holds it (`i128`, `i192`, …). A type parameter bounded by `FromInteger` takes one the
  same way: `val x: T = 42` is `T.fromInteger(42)` in each instance.
- **An integer operand beside one is converted to it.** In `a op b`, where `op` is `+`, `-`, `*`,
  `/`, `rem`, `mod` or `div`, and in a comparison or `==`/`!=`, an operand whose type is an integer, or a type
  parameter bounded by `Integer`, meets an operand of a type that takes integers as
  `T.fromInteger(n)`, on either side: `big * i`, `i * big`, `big < n`, `0 == big`. A chain converts
  each integer beside such an operand. The converted operand is evaluated once, where it stands. A
  compound assignment converts its value into a `BigInt` target, `f *= i`; an integer target keeps
  its type, so `n += big` is an error. Where the type has an [operator method](/spec/operators-and-control-flow/#operator-methods)
  of the operator's name and no overload of it takes an integer, its integer argument is converted
  too, and an integer on its left calls it.
- **Nothing else converts.** Two integer widths still meet only through a conversion (`long(x)`),
  a `real` or a `byte` never converts to a type that takes integers, nor such a value back to an
  integer, `===` compares no converted value, and the bitwise, shift, wrapping and saturating
  operators stay the integers' own. An integer literal is no [pattern](/spec/operators-and-control-flow/#match) for such a
  type, since its value is a call and not a constant: `b match 0 -> …` is an error that says to
  compare with `==`.

## BigDecimal

`BigDecimal`, a class of the core library beside `BigInt`, is a decimal number of any size and any
number of places: an unscaled `BigInt` and a scale, the count of its digits after the point, so
`19.99` is `1999` at scale 2. Where a `real` holds the nearest binary fraction, a `BigDecimal` holds
the decimal exactly, which makes it the number for money and for anything else written in decimal.
It is immutable, and a number, an ordered value and a key: it implements `Numeric`, `Eq` and `Hash`
by value, `FromInteger` and [`FromDecimal`](#decimals-meet-a-type-that-takes-them).

```avin run
main()
  val price: BigDecimal = 19.99
  println(price * 3) // 59.97
  val tenth: BigDecimal = 0.1
  println(tenth + 0.2 == 0.3) // true
  val one: BigDecimal = 1
  println(one / 3) // 0.3333333333333333333333333333333333
  println(one.divide(3, scale = 4)) // 0.3333
  println(one.exactDiv(8)) // Some(0.125)
  println(one.exactDiv(3)) // None
  val x: BigDecimal = 2.345
  println(x.round(2)) // 2.34
  println(x.round(2, rounding = HalfUp)) // 2.35
  val two: BigDecimal = 2.0
  println(two == 2.00) // true
  println(BigDecimal.fromRealShortest(0.1)) // 0.1
  println(BigDecimal(4.50)) // 4.50
  println(f"$x%.1f") // 2.3
```

```text output
59.97
true
0.3333333333333333333333333333333333
0.3333
Some(0.125)
None
2.34
2.35
true
0.1
4.50
2.3
```

- **Making one.** A decimal literal where a `BigDecimal` is expected is that number, read from its
  digits, never through a `real`: `val price: BigDecimal = 19.99` holds exactly 19.99, and `1.5e-3`,
  `1_000.25` and `-0.5` are read the same way. An integer literal of any size is one at scale 0, and
  an integer or a `BigInt` beside one under an operator is converted to one. `BigDecimal(n)` takes an
  integer of any width, a `BigInt` or a number literal, read as it is where a `BigDecimal` is
  expected: `BigDecimal(4.50)` is `4.50` at scale 2, `BigDecimal(1e-30)` is exact, and
  `BigDecimal(0.1) + BigDecimal(0.2) == 0.3`. `BigDecimal(unscaled, scale)` names both parts; a
  negative scale traps. `BigDecimal(text)` reads an optional `-` or `+`, digits with an optional point among or
  around them, and an optional exponent (`e` or `E`, an optional sign, digits); the scale is the
  digits after the point less the exponent, and 0 where that is below 0, so `"1.50"` is scale 2 and
  `"1.5e3"` is `1500`. Nothing else is read, no white space or separators; other text traps, and
  `BigDecimal.parse(text)` answers `None` instead, as it does for a scale beyond an `int`.
- **Text from outside the program** is read by `BigDecimal.parse`, which also answers `None` for an
  exponent, as written, beyond 9999 either way: `BigDecimal("1e1000000000")` is the number, and takes
  hundreds of megabytes for its twelve characters. `BigDecimal.parse(text, maxExponent = n)` sets
  another bound, `0` reading no exponent but zero, and a negative one trapping. Digits written out
  may be any number, since a text that long is as large as the value. `BigDecimal(text)`, for text the
  program itself writes, has no such bound; a literal has
  [the same one](#decimals-meet-a-type-that-takes-them).
- **From a `real`, only explicitly.** A `real` never converts on its own: `d + r` and
  `BigDecimal(r)` are errors that name the two conversions. `BigDecimal.fromRealExact(x)` is the binary fraction `x` holds, every
  digit of it (`0.1` gives `0.1000000000000000055511151231257827021181583404541015625`), and
  `BigDecimal.fromRealShortest(x)` the shortest decimal that reads back as `x`, as `x` prints (`0.1`).
  Both take the least scale that holds the value, and NaN and the infinities trap. `toReal` is the
  nearest `real`, a tie going to the even one, and an infinity of the number's sign beyond the
  greatest finite one.
- **Rounding.** `Rounding` is a data type of seven variants: `HalfEven`, the nearer neighbour with a
  tie to the even digit, the default wherever a rounding is taken; `HalfUp` and `HalfDown`, a tie away
  from and toward zero; `Up` and `Down`, away from and toward zero; `Ceiling` and `Floor`, toward
  positive and negative infinity. There is no mode that traps on an inexact result: an operation that
  must be exact answers an `Option` instead. `x.round(places)` gives the number at that scale, its
  other digits rounded, and a shorter one gains zeros (`2.5` at two places is `2.50`); a negative
  `places` rounds to tens, hundreds and so on, written as a whole number. `x.roundSignificant(n)`
  rounds to at most `n` significant digits. Each takes `rounding = …` by name.
- **Arithmetic.** `+`, `-`, `*` and unary `-` are exact: a sum has the larger scale and a product the
  sum of the scales. `/` gives the quotient to 34 significant digits, rounded half to even; where the
  exact quotient has no more digits than that, it is exact, with no zeros after it beyond the
  dividend's scale less the divisor's (`1 / 4` is `0.25`, `6.00 / 2` is `3.00`). `a.divide(b, scale =
  n, rounding = r)` gives the quotient at `n` places and `a.divSignificant(b, n, rounding = r)` to `n`
  significant digits, `/` being `divSignificant(b, 34)`. `a.exactDiv(b)` answers the exact quotient,
  or `None` where it never ends; where `/` is exact the two agree. `rem` is what is left once the
  quotient cut to a whole number is taken away, with the dividend's sign, `mod` what is left once
  the quotient rounded down is, with the divisor's, and `divRem(b)` answers that
  whole quotient and the remainder from one division. `pow(n)` is exact. A zero divisor traps with
  `division by zero` under every one of them.
- **Equality is by value.** `==`, the ordering and the hash look at the number, not its scale:
  `2.0 == 2.00`, the two hash alike, and they are one key of a map and one member of a set. `scale`
  tells them apart, and `stripTrailingZeros` gives the number at the least scale that holds it
  (`2.500` is `2.5`; a whole number keeps its zeros before the point).
- **Mixing.** An integer of any width and a `BigInt` meet a `BigDecimal` under the five operators,
  the comparisons and `==`, on either side and in chains, and in a compound assignment to a
  `BigDecimal`; a decimal literal beside one is one too (`price + 0.01`, `0 < price < 20.0`). A `real`
  meets one nowhere, nor does a `Rational` ([number types together](#number-types-together)). A decimal literal is no pattern for a `BigDecimal`; compare with `==`.
- **Parts and conversions.** `unscaled`, `scale`, `precision` (the unscaled value's digits, 1 for
  zero), `sign`, `isZero` and `abs`. `toBigInt`, `toLong` and `toInt` take the whole part, toward
  zero; `toLong` and `toInt` trap with `value out of range for long` (or `int`) where it does not fit,
  and `toLongOption` and `toIntOption` answer `None`.
- **Text.** A `BigDecimal` is written in plain digits, never with an exponent: `0.000001`,
  `1000000000000000000000`. Its `Debug` form is the same. Under `%f` the precision is its places,
  rounded half to even, and with none it keeps its own; the flags `+`, space, `0`, `#` and `,` act
  as on a `real` (`${BigDecimal("1234567.5")}%,f` is `1,234,567.5`). Like every number it is
  refused under `%s`, and as one never written with an exponent it is refused under `%e` and `%g`.
- **Identities.** `BigDecimal.zero` and `BigDecimal.one`, at scale 0.

### Decimals meet a type that takes them

A type that implements the core trait `FromDecimal` takes every decimal number exactly, and with it
every integer and every `BigInt`. `BigDecimal` is the library's one; a program's own type joins by
implementing it beside `FromInteger`:

```avin
trait FromDecimal: FromInteger
  static fromDecimal(text: string) -> Self
  static fromBigInt(n: BigInt) -> Self
```

- **A decimal literal where one is expected is its value**, wherever a type is expected, as an
  integer literal is for `FromInteger`. It is `T.fromDecimal(text)`, the text the literal as written
  with its sign and any exponent and without its separators (`-1_000.5e-3` passes `"-1000.5e-3"`),
  so no digit is rounded through a `real`. A type parameter bounded by `FromDecimal` takes one the
  same way. An argument passed for a type parameter another argument decides is expected to be of
  that type, so `assertEq(total, 30.00)` with `total: BigDecimal` reads `30.00` as a `BigDecimal`,
  whichever is written first ([inference](/spec/generics/#inference)).
- **The type decides which literals there are.** `val x: BigDecimal = 1e400` is that number, though no
  `real` holds it. Where the literal is a `real` it is the nearest one, `0.0` for one too small
  (`1e-400`), and one past the greatest `real` is a compile error, `not a number this machine can
  hold`. For a type that takes decimals the exponent, as written, is at most 9999 either way, and one
  past that is a compile error, since a few characters would make a number of gigabytes;
  `BigDecimal.parse(text, maxExponent = n)` reads a larger one.
- **A `BigInt` operand beside one is converted to it**, as `T.fromBigInt(n)`, under the operators,
  the comparisons and `==`, on either side, as an integer operand is for `FromInteger`. A type that
  takes integers alone takes no `BigInt`, except that a [`Rational`](#rational) does.
- **A `real` value is never converted**, and a decimal literal is no pattern for such a type.

## Rational

`Rational`, a class of the `avin.math` module (`import avin.math.Rational`), is an exact fraction: a
`BigInt` numerator over a positive `BigInt` denominator. Where a `real` holds the nearest binary
fraction, a `Rational` holds the quotient itself, so `1/3` is one third and three of them are
exactly one. It is immutable, and a number, an ordered value and a key: it implements `Numeric`,
`Eq`, `Hash` and `FromInteger`.

```avin
import avin.math.Rational

val a = Rational(1, 10) + Rational(2, 10)
println(a)                              // 3/10
println(a == Rational(3, 10))           // true
println(0.1 + 0.2 == 0.3)               // false
println(Rational(1, 3) * 3)             // 1
println(Rational(2, -4))                // -1/2
println(Rational(2, 3).pow(-2))         // 9/4
println(Rational(-7, 2).floor)          // -4
println(Rational(-5, 2).round)          // -3
println(Rational(1, 3).toReal)          // 0.3333333333333333
```

- **Always in lowest terms.** Every `Rational` has a positive denominator and shares no factor
  with its numerator, whatever way it was written: `Rational(2, -4)` is `-1/2`, `Rational(6, 3)` is
  `2/1`, and zero is `0/1`. So equal values are `==`, compare equal and hash alike, and
  `numerator` and `denominator` are one answer for a value.
- **Making one.** `Rational(n, d)` takes two `BigInt`s, two integers of one width, or a `BigInt`
  and an integer in either order; `Rational(n)` takes one of either, making `n/1`. A zero
  denominator traps with `division by zero`, as a zero divisor does for an integer. A `Rational`
  takes integers by [`FromInteger`](#integers-meet-a-type-that-takes-them): `val r: Rational = 5`,
  `r * 2`, `3 - r` and `r == 0` work, chains included.
- **A `BigInt` beside one is converted to it**, as `Rational(n)`, on either side and with nothing lost:
  under the operators, the comparisons and `==`, in chains, and in a compound assignment to a
  `Rational`. A `real` or a `BigDecimal` beside one is an error naming the conversion, and it takes no
  decimal literal: `r * 0.5` says to write `Rational("0.5")`.
- **Arithmetic is exact.** `+`, `-`, `*`, `/` and unary `-` answer the exact fraction and never round;
  only a zero divisor traps. `rem` is the remainder of a division rounded towards zero, taking the
  dividend's sign, and `mod` that of one rounded down, taking the divisor's, as on the integer types. Ordering compares by cross-multiplication.
- **Methods.** `numerator`, `denominator`, `isZero`, `isInteger`, `sign`, `abs`, `reciprocal`
  (trapping for zero), and `pow(n)` for any `int`, a negative `n` being the reciprocal's power,
  `x.pow(0)` being `1` (zero included) and `0.pow(-1)` trapping with `division by zero`.
- **Rounding to a whole number.** `floor` (towards negative infinity), `ceil` (towards positive),
  `truncate` (towards zero) and `round`, each a `BigInt`. `round` takes the nearest whole number
  and sends a tie away from zero, as `math.round` does for a `real`: `5/2` rounds to `3` and `-5/2`
  to `-3`. `fraction` is `self - self.truncate`, with the value's sign.
- **Text.** A `Rational` displays as `n/d`, or as `n` when the denominator is 1, and its `Debug`
  form is the same; a width and alignment apply to the whole text.
- **Reading text.** `Rational(text)` reads a fraction `n/d`, an optional sign and digits over
  digits that are not all zero, or a whole number or decimal as `BigDecimal(text)` reads one,
  exactly and with its exponent, and reduces it; text that is none of these traps, as `BigInt(text)`
  does. `Rational.parse(text)` answers `None` instead, and for an exponent beyond 9999 either way, or
  beyond `n` as `Rational.parse(text, maxExponent = n)`, as `BigDecimal.parse` does. No white space
  is read, and the denominator takes no sign, point or second slash.

  ```avin
  println(Rational.parse("6/8"))        // Some(3/4)
  println(Rational.parse("-1.25"))      // Some(-5/4)
  println(Rational.parse("2.5e-3"))     // Some(1/400)
  println(Rational.parse("1e10000"))    // None
  println(Rational.parse("3/0"))        // None
  println(Rational.parse("3/-4"))       // None
  println(Rational.parse(" 3/4"))       // None
  ```
- **To a `real`.** `toReal` is the nearest `real` to the exact value, a tie going to the even one,
  however large the parts are, and an infinity of the value's sign beyond the greatest finite `real`.
  A value too small for a normal `real` is rounded twice and may be one unit in the last place off.

## Number types together

Two operands of different number types meet under `+`, `-`, `*`, `/`, `rem`, `mod`, the comparisons and
`==` where one type holds every value of the other exactly and is one of the library's, whichever side
each is on. Every other pair is an error that names the conversion to write, on the operand it belongs
to:

| | `int`, `long` | `real` | `BigInt` | `BigDecimal` | `Rational` |
|---|---|---|---|---|---|
| `int`, `long` | `long(n)` | `real(n)` | a `BigInt` | a `BigDecimal` | a `Rational` |
| `real` | `real(n)` | a `real` | `b.toReal` | `BigDecimal.fromRealShortest(x)` or `BigDecimal.fromRealExact(x)` | `q.toReal` |
| `BigInt` | a `BigInt` | `b.toReal` | a `BigInt` | a `BigDecimal` | a `Rational` |
| `BigDecimal` | a `BigDecimal` | `BigDecimal.fromRealShortest(x)` or `BigDecimal.fromRealExact(x)` | a `BigDecimal` | a `BigDecimal` | `Rational(d.toString)` |
| `Rational` | a `Rational` | `q.toReal` | a `Rational` | `Rational(d.toString)` | a `Rational` |

A `BigDecimal` becomes a `Rational` and not the other way round, since every decimal is a fraction and
a fraction such as `1/3` is no decimal. A compound assignment's target keeps its type, so there the
error names the conversion of the value: `total += d.toReal` for a `real` target.

```avin run
import avin.math.Rational

main()
  val b: BigInt = 4
  val q = Rational(1, 3)
  val d: BigDecimal = 0.25
  val x = 1.5
  println(b * q, q - b) // 4/3, -11/3
  println(q < b, b == Rational(8, 2)) // true, true
  println(q + Rational(d.toString)) // 7/12
  println(x * b.toReal, x < q.toReal) // 6, false
```

```text output
4/3, -11/3
true, true
7/12
6, false
```

## Complex

`Complex[T]`, a class of the `avin.math` module (`import avin.math.Complex`), is a complex number
`re + im i` whose two parts are any number type, `T: Numeric`. `Complex[real]` is the usual
floating-point complex number, `Complex[Rational]` the exact one, and `Complex[int]`, `Complex[long]`,
any other width and `Complex[BigInt]` are the Gaussian integers. It is immutable, compared and hashed
by its parts, and what it can do follows from its `T`, each capability under the narrowest bound
that gives it:

```avin run
import avin.math.Complex
import avin.math.Rational

main()
  val z = Complex(3, 4)
  println(z * z.conj) // 25+0i
  println(z.norm) // 25
  println(Complex(27, 23).divMod(Complex(8, 1))) // (4+2i, -3+3i)
  println(Complex(4, 2).gcd(Complex(6, 0))) // 2+0i
  val q = Complex(Rational(1, 2), Rational(1, 3))
  println(q / Complex(Rational(0), Rational(1))) // 1/3-1/2i
  val w = Complex(-4.0, 0.0)
  println(w.sqrt) // 0+2i
  println(Complex(-4.0, -0.0).sqrt) // 0-2i
  println(Complex(1.0, 1.0).abs) // 1.4142135623730951
  println(Complex.i[real]().pow(Complex.i[real]())) // 0.20787957635076193+0i
  val n: Complex[int] = 5
  println(n * 2 + Complex.i[int]()) // 10+1i
```

```text output
25+0i
25
(4+2i, -3+3i)
2+0i
1/3-1/2i
0+2i
0-2i
1.4142135623730951
0.20787957635076193+0i
10+1i
```

- **Every number type.** `Complex(re, im)`, `Complex(re)` with a zero imaginary part, and the
  imaginary unit `Complex.i[T]()`. `+`, `-`, `*` and unary `-` through `Add`, `Sub`, `Mul` and `Neg`,
  with `Complex[T].zero` and `Complex[T].one`, so `sum`, `product` and code generic over those
  traits take it. `conj`, `norm` (`re * re + im * im`, in `T`), `isZero`, `isReal`, `scale(k)` (each
  part times a `T`) and `pow(n)` for a whole `n` at least zero, `z.pow(0)` being one; a negative `n`
  traps with `negative exponent`. The arithmetic is `T`'s: over a fixed-width integer a part past the
  width's bounds traps, as that width's own arithmetic does.
- **Literals.** An integer literal is a `Complex` where one with integer, `real`, `BigInt`,
  `Rational` or `BigDecimal` parts is expected, `val z: Complex[int] = 5`, and an integer meets one
  under an operator or a comparison on either side (`FromInteger`): `z * 2`, `1 - z`, `z == 0`. An
  integer that does not fit a fixed width traps where it meets the `Complex`.
- **The ring structure.** Every `Complex[T]` is a `CommutativeRing`
  ([algebraic structures](/spec/generics/#algebraic-structures)); over a `T` that is a `EuclideanRing` it is a
  `EuclideanRing`, and over a `T` that is a `Field` it is a `Field`, so code generic over those traits
  takes it.
- **The Gaussian integers**, `T: EuclideanRing`: an integer of any width or `BigInt`. `a div b`
  (`Quotient`) is the Euclidean quotient: `a * conj(b) / norm(b)` rounded part by part to the nearest
  whole number, a tie going down, so at a tie it agrees with an integer's `div`
  (`Complex(-7, 0) div Complex(2, 0)` is `-4+0i`, as `-7 div 2` is `-4`) and elsewhere it is the
  nearest rather than the floor (`Complex(-4, 0) div Complex(3, 0)` is `-1+0i`). `a mod b` (`Mod`) is the remainder
  `r = a - (a div b) * b`, so `a == (a div b) * b + a mod b` and `r.norm` is at most half of
  `b.norm`; `a.divMod(b)` gives both. A zero divisor traps, with `division by zero` from `div` and
  `divMod` and `modulo by zero` from `mod`, as an integer's do. `gcd` is a greatest common divisor by
  Euclid's algorithm, given as its associate with a positive real part and a non-negative imaginary
  part (`gcd(0, 0)` is `0`); `normalized` is that associate of any value and `euclideanNorm` is
  `norm` as a `BigInt`; `isUnit` is whether the norm is one (`1`, `-1`, `i`, `-i`); `a.divides(b)` is
  whether `b` is a multiple of `a`, zero dividing only zero, and `b.isMultipleOf(a)` is the same
  question asked the other way.
- **Exact division**, `T: Field` (`real` and `Rational`): `/` (`Div`) and `reciprocal`, by Smith's method,
  which divides by the larger part of the divisor first, so no intermediate product overflows or
  underflows where the quotient does not, and which is exact over `Rational`. A zero divisor divides
  each part by zero: over `Rational` that traps with `division by zero`, over `real` it gives
  infinities and NaNs, `(1+1i) / 0` being `inf+infi`.
- **The elementary functions**, `T: Float` ([`Float`](/spec/system-library/#float)): `abs` (the
  magnitude, by `hypot`), `arg` (in `[-pi, pi]`), `toPolar`, `Complex.fromPolar(r, theta)`, `exp`,
  `log`, `sqrt`, `pow(w)` with a complex exponent and `pow(x)` with a real one, `sin`, `cos`, `tan`,
  `sinh`, `cosh` and `tanh`. Each is on its principal branch; `log`, `sqrt` and `pow` are cut along
  the negative real axis, and the sign of a zero imaginary part chooses the side:
  `Complex(-1.0, 0.0).log` is `0+pi i` and `Complex(-1.0, -0.0).log` is `0-pi i`. At the infinities,
  the NaNs and the signed zeros each gives the values of the IEEE 754 annex for complex arithmetic in
  its current revision (`tanh(0 + inf i)` is `0+NaNi`), the signs it leaves open chosen as written in
  the library: `exp(-inf + inf i)` is `0+0i`. `pow` computes `exp(w * log(z))`, except that a zero
  exponent gives one (`0.pow(0)` included), zero raised to a power with a positive real part gives
  zero, and a positive real value raised to a real power is that part's `pow`, so `Complex(4.0,
  0.0).pow(0.5)` is exactly `2+0i`. Two results are not those of the annex: a quotient whose two
  parts both come out NaN is not recovered to an infinity or a zero, so `(1+1i) / (inf+inf i)` is
  NaN rather than zero; and `exp` and the hyperbolic functions overflow where `exp(re)` does, even
  where a part of the result would be finite.
- **Text.** A value displays as its real part, then its imaginary part with its sign, then `i`:
  `3+4i`, `3-4i`, `0+1i`, `1.5-0i`, `NaN+infi`, `1/2-2/3i`, each part as its type writes it; a
  width and alignment apply to the whole text. The `Debug` form is the same.

## Quaternion

`Quaternion[T]`, a class of the `avin.math` module (`import avin.math.Quaternion`), is a quaternion
`w + x i + y j + z k` whose four parts are any number type, `T: Numeric`, with `i * i == j * j == k *
k == i * j * k == -1`. `w` is the scalar part and `x`, `y`, `z` the vector part. `Quaternion[real]` is
the floating-point quaternion that describes rotations in space, and `Quaternion[Rational]` the exact
one. It is immutable, compared and hashed by its parts, and its multiplication does not commute:
`i * j` is `k` but `j * i` is `-k`. What it can do follows from its `T`, each capability under the
narrowest bound that gives it:

```avin run
import avin.math.{Quaternion, Rational}

main()
  val i = Quaternion.i[int]()
  val j = Quaternion.j[int]()
  println(i * j) // 0+0i+0j+1k
  println(j * i) // 0+0i+0j-1k
  val q = Quaternion(1, 2, 3, 4)
  println(q * q.conj) // 30+0i+0j+0k
  val a = Quaternion(Rational(1), Rational(2), Rational(3), Rational(4))
  val b = Quaternion(Rational(2), Rational(-1), Rational(0), Rational(3))
  println(a / b) // 6/7-2/7i+8/7j+1/7k
  println(a / b * b == a) // true
  println(b * (a / b) == a) // false
  println(Quaternion(-4.0).sqrt) // 0+2i+0j+0k
  val turn = Quaternion.fromAxisAngle((0.0, 0.0, 1.0), real.pi() / 2.0)
  println(turn.rotate((1.0, 0.0, 0.0)))
  val half = Quaternion.fromAxisAngle((0.0, 0.0, 1.0), real.pi())
  println(Quaternion(1.0).slerp(half, 0.5))
  val n: Quaternion[int] = 5
  println(n * 2 + Quaternion.k[int]()) // 10+0i+0j+1k
```

```text output
0+0i+0j+1k
0+0i+0j-1k
30+0i+0j+0k
6/7-2/7i+8/7j+1/7k
true
false
0+2i+0j+0k
(2.220446049250313e-16, 1, 0)
0.7071067811865475+0i+0j+0.7071067811865475k
10+0i+0j+1k
```

- **Every number type.** `Quaternion(w, x, y, z)`, `Quaternion(w)` with a zero vector part, and the
  units `Quaternion.i[T]()`, `j[T]()` and `k[T]()`. `+`, `-`, `*` (the Hamilton product) and unary
  `-` through `Add`, `Sub`, `Mul` and `Neg`, with `Quaternion[T].zero` and `Quaternion[T].one`.
  `conj` (`w - x i - y j - z k`), `norm` (`w * w + x * x + y * y + z * z`, in `T`, the square of the
  magnitude, with `q * q.conj == q.conj * q == q.norm` and the norm of a product the product of the
  norms), `dot` (the sum of the products of the parts), `scalar` (`w`), `vector` (the tuple `(x, y,
  z)`), `isZero`, `isReal` (whether the vector part is zero), `scale(k)` and `pow(n)` for a whole `n`
  at least zero; a negative `n` traps with `negative exponent`. The arithmetic is `T`'s, trapping
  where a fixed width's would.
- **Literals.** An integer literal is a `Quaternion` where one with integer, `real`, `BigInt`,
  `Rational` or `BigDecimal` parts is expected, and an integer meets one under an operator or a
  comparison on either side (`FromInteger`), as with `Complex`.
- **The ring structure.** Every `Quaternion[T]` is a `Ring`, and over a `T` that is a `Field` a
  `DivisionRing` ([algebraic structures](/spec/generics/#algebraic-structures)). It is no
  `CommutativeRing`, so no `Field`, and it has no Euclidean division: no `div` or `mod`, at any `T`.
- **Division**, `T: Field` (`real` and `Rational`): `reciprocal` is `conj / norm`, the inverse on
  both sides, and `/` (`Div`) divides on the right, `a / b == a * b.reciprocal`, so `(a / b) * b ==
  a`; the left quotient, with `b * (b.reciprocal * a) == a`, is written `b.reciprocal * a`. The
  parts are scaled by the largest of them first, so the norm does not overflow or underflow where
  the reciprocal would not. A zero divisor divides each part of the dividend by zero: over
  `Rational` that traps with `division by zero`, over `real` it gives infinities and NaNs, and the
  reciprocal of zero is `inf+NaNi+NaNj+NaNk` there, as `1 / 0` is.
- **Floating-point parts**, `T: Float`: `abs` (the magnitude, by `hypot`), `normalize` (the value
  over its magnitude; zero gives NaNs), `exp`, `log`, `sqrt` and `pow(p)` with a real exponent.
  Each is the complex function of the same name taken in the plane of the value's axis: with `r` the
  length of the vector part and `u` its direction, `f(w + r u)` is `a + b u` where
  `Complex(w, r).f` is `a + bi`. So a value whose `y` and `z` are zero gets exactly `Complex`'s
  result in `w` and `x`, its principal branch and its special values included, and a real value takes
  `i` as its axis, the signs of its zero parts kept: `Quaternion(-4.0, -0.0, 0.0, 0.0).sqrt` is
  `0-2i+0j+0k`. An infinite vector part points along its infinite parts, and a part off the axis
  stays a zero even where the result along the axis is infinite or NaN: `Quaternion(1.0, 0.0, inf,
  0.0).sqrt` is `inf+0i+infj+0k`. A NaN part makes the whole vector part NaN.
- **Rotations**, `T: Float`. `Quaternion.fromAxisAngle(axis, angle)` is the unit quaternion of the
  rotation by `angle` radians about the tuple `axis`, counterclockwise looking down the axis towards
  the origin, the axis scaled to length one first (a zero axis gives a NaN vector part).
  `q.rotate(v)` turns the tuple `v` by `q v q.reciprocal`, so any value but zero rotates as its
  normalized value does, and `(p * q).rotate(v) == p.rotate(q.rotate(v))` within rounding.
  `a.slerp(b, t)` is the spherical linear interpolation, the rotation `t` of the way along the
  shorter arc from `a` to `b` at constant angular speed: both are normalized first, `b` is negated
  where `-b` is the nearer (it is the same rotation), `t == 0.0` gives `a.normalize` exactly, and a
  `t` outside `[0, 1]` goes on along the same arc.
- **Text.** A value displays as its scalar part, then each vector part with its sign and its unit:
  `1+2i+3j+4k`, `1-2i+3j-4k`, `NaN+infi-infj+0k`, each part as its type writes it; a width and
  alignment apply to the whole text. The `Debug` form is the same.

## byte

`byte` is an octet with a value from 0 to 255. It is the element of binary data — file contents,
network buffers, encoded text — rather than a small number, so it has equality, ordering, the
bitwise operators `&`, `|`, `^` and `~`, and shifts, but no arithmetic. `int(b)` gives its value
(0–255), and `byte(n)` makes one from an integer, trapping when `n` is outside 0–255. An integer
literal in a `byte` context must be in 0–255: `val mask: byte = 0xf0`.

A character literal of an ASCII character, U+0000 to U+007F, escapes included (`'\n'`, `'\\'`,
`'\''`, `'\u{7f}'`), is the byte of its code where a `byte` is expected, as an integer literal takes
its expected type: beside a byte in a comparison or a chain, as a binding, parameter, argument,
result, field or collection element of type `byte`, as `byte('0')`, and as a literal or range
pattern matching a byte, in `match` arms and clauses alike. A byte scanner compares its input with
the characters it looks for:

```avin run
digitValue(b: byte) -> int
digitValue('0' <= b <= '9') = int(b) - int('0')
digitValue(_) = -1

kind(b: byte) -> string = b match
  '"' -> "quote"
  'a'..'z' | 'A'..'Z' -> "letter"
  ' ' | '\t' | '\n' -> "space"
  _ -> "other"

main()
  val bytes = "7\"x".bytes
  println(digitValue(bytes(0))) // 7
  println(bytes(1) == '"') // true
  println(kind(bytes(1))) // quote
  println(kind(bytes(2))) // letter
  val newline: byte = '\n'
  println(int(newline)) // 10
```

```text output
7
true
quote
letter
10
```

- **Only a literal becomes a byte.** A `char` variable or any other `char` expression is never
  converted: `b == c` with `c: char` is an error, and `byte(c)` does not convert either; a character's
  code is `int(c)`.
- **Only an ASCII character has a byte.** A literal of any other character where a byte is expected
  is an error naming the character and its code: `val b: byte = 'é'` is refused, since a byte holds
  only ASCII characters.
- **Elsewhere a character literal is a `char`.** A literal with nothing expecting a byte, `val c =
  'a'`, or a type parameter nothing else decides is a `char`.
- **Among overloads a character literal prefers `char`.** Where an overload takes a `char` at the
  argument, or a type parameter, the literal is a `char`: `describe('a')` calls `describe(c: char)`
  beside `describe(b: byte)`. Where none does but one takes a `byte`, the literal is a byte:
  `code('a')` calls `code(b: byte)` beside `code(s: string)`, and `width('a')` calls `width(b: byte)`
  beside `width(n: int)`. Only an ASCII literal becomes a byte there too, so `code('é')` is refused
  as a byte, naming the character, rather than finding no overload.

## real and char

`real` arithmetic follows IEEE 754, including NaN and signed zero; comparisons with NaN are false
except `!=`, while `compare`, which the sorts, the sorted collections and the operators of generic code
go by, puts NaN [after every other real](/spec/equality-and-memory/#equality). `x.isNaN`, `x.isInfinite` (either infinity) and `x.isFinite` (neither) classify a
value, and each value is exactly one of NaN, infinite or finite. `x.toInt` and `x.toLong` are
`int(x)` and `long(x)`, truncating toward zero and trapping on NaN, an infinity and a value beyond
the bounds; `x.toIntOption` and `x.toLongOption` answer `Some` of the same number, or `None` where
those trap, for numbers from outside the program. `x.toReal` is `x`. There is no implicit fused multiply-add. The square root, the logarithm,
trigonometry and [the like](/spec/system-library/#the-methods-of-a-real) are methods, `x.sqrt` and
`x.abs`, which need no import. The module [`avin.math`](/spec/system-library/#avinmath) has them as
functions, `math.sqrt(x)`, with others that are functions alone, such as `floor` and `round`.

`x.toBits` is the IEEE 754 binary64 encoding of `x` as a `long`, sign bit highest, and
`real.fromBits(bits)` the number of an encoding: `1.0.toBits` is `0x3FF0000000000000`, `(-0.0).toBits`
is `long.MinValue`, and the two are inverses for every encoding, a NaN's payload included. Since
there is no single-precision type, binary32 is reached through its encoding, for a file format or a
wire protocol that carries one: `real.fromBits32(bits: int)` widens a binary32 exactly, and
`x.toBits32` rounds `x` to the nearest binary32, ties to even, a magnitude past binary32's greatest
finite value becoming an infinity and one below half its least subnormal a zero of the same sign.
A NaN narrows to a quiet NaN, keeping as much of its payload as the platform's conversion does (on
ARM64 and x86-64, the top 22 bits), so a signaling binary32 NaN comes back from
`real.fromBits32(b).toBits32` with its quiet bit set; every other binary32 comes back as it was.

```avin run
main()
  println(1.0.toBits == 0x3FF0000000000000) // true
  println(real.fromBits(0x4000000000000000)) // 2
  println(real.fromBits32(0x3DCCCCCD)) // 0.10000000149011612
  println(0.1.toBits32 == 0x3DCCCCCD) // true
  println(1e39.toBits32 == 0x7F800000) // true
```

```text output
true
2
0.10000000149011612
true
true
```

`char` supports ordering and equality but no
arithmetic; `int(c)` and `char(n)` convert.

A `char` has these methods, classifying by the Unicode Character Database:

| Method | Meaning |
|---|---|
| `isDigit` | A decimal digit of any script (category `Nd`) |
| `isLetter` | A letter of any script (categories `Lu`, `Ll`, `Lt`, `Lm`, `Lo`) |
| `isLetterOrDigit` | `isLetter` or `isDigit` |
| `isAscii` | U+0000 to U+007F |
| `isAsciiDigit` | `0` to `9` |
| `isAsciiLetter` | `a` to `z` or `A` to `Z` |
| `isWhitespace` | A space separator other than the non-breaking ones (U+00A0, U+2007, U+202F), or U+0009 to U+000D, or U+001C to U+001F; this is not `strip`'s test, which is the `White_Space` property and so counts U+00A0 |
| `isSpaceChar` | A character of category `Zs`, `Zl` or `Zp` |
| `isUpper`, `isLower` | Cased and upper, cased and lower |
| `isControl` | U+0000 to U+001F and U+007F to U+009F |
| `displayWidth` | The columns of a terminal it takes drawn on its own: 2, 1, or 0 ([Display width](#display-width)) |
| `byteLength` | The number of bytes UTF-8 encodes it in, 1 to 4: what it adds to a string's `byteLength`, and how far the next character is in one |
| `toUpper`, `toLower` | The simple case mapping, one character for one: `'ß'.toUpper` is `'ß'` |
| `asDigit` | The digit's value in radix 36: a decimal digit of any script gives its value, an ASCII or fullwidth letter, either case, gives 10 to 35; any other character gives -1 |

`toInt` reads the digits `isAsciiDigit` accepts, not every digit `isDigit` does, so a program that
collects digits to read as a number tests them with `isAsciiDigit`.

## string

`string` is a built-in value type with no identity: two equal strings are interchangeable, and
`===` is not defined on them. It is immutable UTF-8.

`string` is a built-in type, not a class. It is final; its representation is its own, a length and its
bytes inline in one object; it gets its methods from the library through `impl string`; and it
conforms to traits through `impl` (`Eq`, `Hash`, `Ord`, `Display`). A type pattern `s: string` on an
`Any` matches it like any other type.

- `s.byteLength` is O(1). Iteration is by `char` (`s.chars`), by byte (`s.bytes`), or by
  user-perceived character (`s.graphemes`).
- There is no `s(i)` returning a char by index, because that would be O(n) behind O(1) syntax.
  Slicing takes byte offsets and traps on an offset that is not a character boundary.
- `+` concatenates two strings and nothing else. Other values reach text through interpolation
  (`s"${x}"`) or `x.toString`, both of which use `Display`.
- Ordering is by code point, which for UTF-8 is byte order.

The library's methods on `string`. They take and answer two kinds of number, both `int`, and each
method's row below says which:

- A **byte offset** is a place in the encoding, from 0 to `byteLength`. The searches (`indexOf`,
  `lastIndexOf`, `indexWhere`, `lastIndexWhere`, and a regex match's `start` and `end`) answer one;
  `slice`, `sliceFrom`, `sliceUntil`, `charAt`, `byteAt` and `startsWith(p, at)` take one. A string
  holds at most the largest `int` bytes.
- A **character count** is a number of characters. `charCount` answers one; `take`, `drop`,
  `takeRight`, `dropRight`, `splitAt` and the padding widths take one.

The two agree only where every character before the place is ASCII, so a search's answer is given
to `sliceFrom` or `sliceUntil`, never to `drop` or `take`: in `"step… done"`, `indexOf("done")` is 8
(the ellipsis is three bytes), `sliceFrom(8)` is `done`, and `drop(8)` is `ne`, the text past eight
characters. Every offset a search answers is one where a character begins, or the end, so it can be
given to `charAt`, `slice`, `sliceFrom` or `sliceUntil` again, and a search from an offset inside a
character never traps: it starts from the next character, or searching back, from the one the
offset is inside. A search's -1 given to a method taking a byte offset traps, where `drop` and
`take` would clamp it.

| Method | Result |
| --- | --- |
| `byteLength` | The number of bytes, O(1) |
| `charCount` | The number of characters, O(n) |
| `isEmpty`, `nonEmpty` | Whether it has no bytes, or some |
| `startsWith(p)`, `endsWith(p)`, `contains(p)` | Whether `p`, a string or a `char`, occurs at the start, the end, anywhere; the empty string occurs in every string, and no `char` in the empty string. `"aeiou" contains c` asks whether `c` is a vowel |
| `startsWith(p, at)` | Whether `p` occurs at byte offset `at`; false when it would reach outside the string, and the empty string occurs only where a character begins or at the end |
| `byteAt(at)`, `charAt(at)` | The byte at offset `at`, and the character whose encoding begins there; each traps when `at` is outside the string, and `charAt` also when `at` is inside a character's encoding |
| `slice(from, until)` | The bytes from byte offset `from` up to byte offset `until`; traps unless `0 <= from <= until <= byteLength()` and both offsets are character boundaries |
| `sliceFrom(from)`, `sliceUntil(until)` | The text from byte offset `from` to the end, and before byte offset `until`: `slice(from, byteLength)` and `slice(0, until)`, trapping as `slice` does, a search's -1 included. `s.sliceFrom(s.indexOf(x))` is the text from the first `x` |
| `toUpper`, `toLower` | Each character's simple case mapping, one character for one, as `char`'s methods of the same names map it: `"straße".toUpper` is `STRAßE`. The full mappings, by which it is `STRASSE` and a final sigma is `ς`, and title case are [`avin.unicode`'s](/spec/system-library/#full-case-mapping-and-folding) `upperCase`, `lowerCase` and `titleCase` |
| `normalize(form)`, `isNormalized(form)` | The string in a Unicode normalization form, `Nfc`, `Nfd`, `Nfkc` or `Nfkd`, and whether it is in it already ([Normalization](#normalization)) |
| `strip`, `stripLeading`, `stripTrailing` | Without the Unicode `White_Space` characters at both ends, the start, the end |
| `trim` | Without the characters up to U+0020, the ASCII controls and the space, at both ends |
| `repeat(n)` | `n` copies joined; empty for zero; traps when `n` is negative |
| `replace(old, new)` | Every occurrence of `old`, left to right and not overlapping, replaced by `new`; an empty `old` occurs nowhere |
| `indexOf(p)`, `indexOf(p, from)` | The byte offset of the first `p`, a string or a `char`, at or after `from` (default 0; below 0 counts as 0); -1 when there is none or `from` is past the end. The empty string is found at `from`, or at the next character when `from` is inside one |
| `lastIndexOf(p)`, `lastIndexOf(p, end)` | The byte offset of the last `p`, a string or a `char`, beginning at or before `end` (default `byteLength`); -1 when there is none. The empty string is found at `end`, at the start of the character `end` is inside, or at `byteLength` when `end` is past it |
| `indexWhere(f)`, `indexWhere(f, from)` | The byte offset of the first character satisfying `f`, at or after `from`; -1 when none does |
| `lastIndexWhere(f)`, `lastIndexWhere(f, end)` | The byte offset of the last character satisfying `f` that begins at or before `end` (default: the whole string); -1 when none does or `end` is below 0 |
| `head`, `last` | The first and the last character; each traps on the empty string |
| `headOption`, `lastOption` | `Some` of the first or the last character; `None` for the empty string |
| `stripPrefix(p)`, `stripSuffix(s)` | Without `p` at the start, without `s` at the end; the string unchanged where it is not there |
| `capitalize`, `decapitalize` | With a lower-case first character mapped to upper case, or an upper-case one to lower case, and unchanged otherwise |
| `stripMargin()`, `stripMargin(c)` | Each line with its leading blanks (every character up to and including U+0020: control characters and spaces) and the margin character after them (a vertical bar, or `c`) removed; a line whose first character past its blanks is not the margin is unchanged, and the line terminators, `\n` and `\r\n`, stay. It suits a [text block](/spec/strings-and-formatting/#text-blocks) whose lines must keep indentation of their own |
| `indent(n)` | Each line that is not blank with `n` spaces in front of it; a line of nothing but spaces and tabs and the line terminators are kept; traps when `n` is negative |
| `dedent` | Each line without the indentation the lines that are not blank share: the least number of spaces and tabs, each one character, at their start; a blank line loses up to as many, and the terminators are kept |
| `center(w, c)` | At least `w` characters, `c` (default `' '`) repeated on both sides, the odd one after; `w` counts characters, and a string already that long is unchanged |
| `truncate(w, e)` | At most `w` characters: the string itself when it is no longer, or else as many characters from the start as fit with the ellipsis `e` (default `"…"`) after them; an ellipsis longer than `w` is left off, and a `w` of 0 or less keeps nothing. `truncateWidth` counts columns instead |
| `replaceFirst(old, new)` | The first occurrence of `old` replaced by `new`; unchanged when there is none or `old` is empty |
| `count(p)` with a string or a `char` | The number of occurrences of `p`, left to right and not overlapping (`"aaaa".count("aa")` is 2, `"banana".count('a')` is 3); 0 for an empty `p` |
| `before(p)`, `after(p)` | `Some` of the text before, or after, the first `p`, or `None` when there is none; an empty `p` is found at the start. `"key=value".after("=")` is `Some("value")`, with no offset to get wrong |
| `beforeLast(p)`, `afterLast(p)` | `Some` of the text before, or after, the last `p`, or `None`; an empty `p` is found at the end. `path.afterLast("/")` is a base name |
| `splitOnce(sep)`, `splitOnceLast(sep)` | `Some` of the pair of texts either side of the first, or the last, `sep`, or `None` when there is none: `"a=b=c".splitOnce("=")` is `Some(("a", "b=c"))` |
| `words` | The runs of characters that are not `White_Space`, as a `Vector[string]`; none is empty, so a blank string has none |
| `chars` | The characters, in order, as a `Vector[char]` |
| `graphemes` | The extended grapheme clusters, the characters a reader sees, in order, as a `Vector[string]`: `"👩🏽‍💻".graphemes` is one string of four characters ([Grapheme clusters](#grapheme-clusters)) |
| `graphemeCount` | The number of extended grapheme clusters, O(n): `"e\u{301}"` holds one |
| `bytes` | The bytes of the encoding, in order, as a `Vector[byte]` |
| `utf8` | The bytes of the encoding in a new `Array[byte]`, `byteLength` of them, which the caller owns: each call makes another, so writing to one changes neither the string nor any other. It is what a file, a socket or a request body is written from, and `string.fromUtf8(s.utf8)` is `Ok(s)` |
| `count(p)` with a function | The number of characters satisfying `p` |
| `split(sep)` | The pieces between the occurrences of `sep`, as a `Vector[string]`; empty pieces are kept (`",a,,b,".split(",")` has five pieces), and a string without `sep` is one piece (`"".split(",")` is `[""]`). An empty `sep` gives the characters, each a one-character string (`"abc".split("")` is `["a", "b", "c"]`), and `"".split("")` is `[]` |
| `lines` | The lines as a `Vector[string]`, each ended by `\n` or `\r\n` and shown without it; a terminator at the very end starts no further line, so `"a\nb\n".lines` is two lines and `""` has none. A `\r` not before `\n` stays in its line |
| `isBlank` | Whether it has only `White_Space` characters, so the empty string is blank |
| `reverse` | The characters in the opposite order |
| `padStart(w, c)`, `padEnd(w, c)` | At least `w` characters, `c` (default `' '`) repeated before, after; `w` counts characters, not bytes, and a string already that long is unchanged |
| `padTo(n, c)` | As `padEnd(n, c)`, the name a sequence's padding has |
| `displayWidth` | The columns of a terminal it takes, cluster by cluster ([Display width](#display-width)) |
| `padStartWidth(w, c)`, `padEndWidth(w, c)` | At least `w` columns of a terminal wide, `c` (default `' '`) repeated before, after as often as it fits, and a space for a column a wide `c` leaves over; a string already that wide is unchanged, and a `c` that takes no column traps when padding is needed |
| `truncateWidth(w, e)` | At most `w` columns wide: the string itself when it fits, or else as many whole clusters from the start as fit with the ellipsis `e` (default `"…"`) after them; an ellipsis wider than `w` is left off, and a `w` of 0 or less keeps nothing |
| `equalsIgnoreCase(o)` | Whether the two are equal after each character's simple lower-case mapping. [`avin.unicode`'s](/spec/system-library/#full-case-mapping-and-folding) `equalsFolded` compares by full case folding, by which `Straße` equals `STRASSE` |
| `take(n)`, `drop(n)` | The first `n` characters, all but the first `n`; `n` is a character count, not a byte offset, and is clamped to the string, so 0 or less takes none. The text before or from a search's answer is `sliceUntil`'s or `sliceFrom`'s |
| `takeRight(n)`, `dropRight(n)` | The last `n` characters, all but the last `n`; `n` is a character count |
| `toInt`, `toLong` | The number written in decimal: an optional `-` or `+`, then one or more ASCII digits and nothing else; a trap otherwise, whose reason is the `message` of the `NumberError` the `Result` form answers: `"4x" is not a number`, or, for a number that does not fit the type, `"99999999999" is outside int's range, -2147483648 to 2147483647` |
| `toReal` | The number written as a decimal fraction, correctly rounded: an optional sign, digits with an optional point, an optional exponent (`3.25`, `-.5`, `1e10`); a trap, as `toInt`'s, for anything else, including white space, `nan`, `inf`, hexadecimal, and a number too large to be finite |
| `toIntOption`, `toLongOption`, `toRealOption` | `Some` of the number `toInt`, `toLong` or `toReal` reads, and `None` where it would trap |
| `parseInt(radix)`, `parseLong(radix)` | `Some` of the number written with digits of base `radix`, 2 to 36 (`0`–`9`, then `a`–`z` in either case) after an optional `-` or `+`, and `None` for text that is not such a number or does not fit the type; a `radix` outside 2 to 36 traps, being the caller's mistake and not the text's. `"ff".parseInt(16).get` traps where the text is no number |
| `toIntResult`, `toLongResult`, `toRealResult` | `Ok` of the number the `Option` form reads, or `Err` of a `NumberError` saying why there is none: `NotANumber(text)` for a text that does not write such a number, `NumberOutOfRange(text, target)` for one that does and is too large for the type `target` names (`"int"`, `"long"` or `"real"`). Its `message` is the reason the reading that traps gives: `"4x" is not a number`, `"3000000000" is outside int's range, -2147483648 to 2147483647` (`long`'s likewise), `"1e400" is outside real's range`. `"hello".toRealResult` is the first and `"1e9999".toRealResult` the second; a number too small to tell from zero reads as zero |
| `toBool`, `toBoolOption` | `true` for the text `true`, `false` for `false`, exactly (no other case, no white space); `toBool` traps on any other text, `"True" is not true or false`, and `toBoolOption` answers `None` |
| `map(f)`, `flatMap(f)` | A string of `f` applied to each character: `f` answers a `char` for `map` and a `string` for `flatMap`, and the results are joined in order |
| `filter(p)`, `filterNot(p)` | The characters that do, or do not, satisfy `p`, in order |
| `foreach(f)` | Calls `f` on each character, in order |
| `exists(p)`, `forall(p)` | Whether some, or every, character satisfies `p`; false and true for the empty string |
| `find(p)` | `Some` of the first character satisfying `p`, or `None` |
| `takeWhile(p)`, `dropWhile(p)` | The longest prefix whose characters all satisfy `p`, and the string without it |
| `span(p)`, `partition(p)` | A pair of strings: the longest prefix satisfying `p` and the rest; the characters that satisfy `p` and those that do not |
| `splitAt(n)` | The pair of the first `n` characters and the rest; `n` is a character count, clamped as `take`'s is |
| `tail`, `init` | All but the first, and all but the last, character; each traps on the empty string |
| `charIterator()` | The characters as an `Iterator[char]` that decodes one character for each `next()`, making no vector |
| `split(c)`, `split(sep, limit)`, `split(c, limit)` | `split` with a `char` separator; and with at most `limit` pieces, the last holding the rest of the text with its separators. A `limit` of 0 or less sets none, 1 gives the whole string, and an empty string separator gives the characters: the first `limit - 1` alone, then the rest as the last piece |
| `stripLineEnd` | Without one `\n` or `\r\n` at its end; a lone `\r`, or no terminator, leaves it unchanged |
| `compareIgnoreCase(o)` | The sign of the comparison after each character's simple lower-case mapping: negative, zero or positive |

```avin
val word = "café"
println(s"${word.byteLength} ${word.charCount}")   // 5 4
println(word.slice(3, 5))                               // é
println(word.slice(0, 4))                               // traps: offset 4 is inside `é`
```

A string has no `length` or `size`, since its length is counted in characters or in bytes, and
asking for one names both; nor does `*` repeat it, and the error names `repeat`:

```avin
word.length    // `string` has no member `length`; a string counts its characters with `charCount` and its bytes with `byteLength`
word.toUpperCase  // `string` has no member `toUpperCase`; a string maps its case with `toUpper` and `toLower`, as a `char` does
"-" * 3        // `*` needs two values of one type, not `string` and `int`; a string is repeated by `repeat`, as in `text.repeat(n)`
```

### Strings from bytes

Bytes become a string through two [static members](/spec/declarations/#static-members-of-built-in-types)
of `string`, which check that the bytes are UTF-8, since a string's bytes always are:

| Static member | Result |
| --- | --- |
| `string.fromUtf8(bytes: Array[byte])` | `Ok` of the text the bytes encode, or `Err` of a `Utf8Error` |
| `string.fromUtf8Lossy(bytes: Array[byte])` | The text, with U+FFFD, the replacement character, in place of each maximal run of bytes that is not UTF-8: a sequence the bytes end inside is one replacement, a stray continuation byte another |

`data Utf8Error(offset: long, truncated: bool)` says where and why: `offset` is the byte offset at
which the first sequence that is not a character begins, and `truncated` is true where the bytes end
inside a sequence that more bytes could complete, and false where they hold one no continuation
could make a character. Refused are a continuation byte that begins nothing, an overlong encoding
(`C0 AF` for `/`), a surrogate (`ED A0 80`), a value past U+10FFFF (`F4 90 80 80`), a byte no
sequence begins with (`FF`), and a sequence cut short.

```avin
val bytes = "naïve".utf8
println(string.fromUtf8(bytes))                          // Ok(naïve)
val cut: Array[byte] = [0x61, 0xE2, 0x82]
println(string.fromUtf8(cut))                            // Err(Utf8Error(1, true))
println(string.fromUtf8Lossy(cut))                       // a�
```

### Normalization

The same text can be more than one sequence of characters: `é` is one character, U+00E9, or two,
`e` and the combining acute accent U+0301, and `==` compares characters, so the two are not equal.
`s.normalize(form)` puts a string in one of the four Unicode normalization forms (UAX #15), the
values of `NormalizationForm`, and `s.isNormalized(form)` says whether it is in that form already,
by the Unicode Character Database 17.0.0, the one `char`'s methods answer from:

| Form | Meaning |
|---|---|
| `Nfc` | NFC: canonical decomposition, then canonical composition. The form for storing and sending text |
| `Nfd` | NFD: canonical decomposition, the combining marks in canonical order |
| `Nfkc` | NFKC: compatibility decomposition, then canonical composition: `ﬁ` is `fi`, `①` is `1`, a fullwidth `Ａ` is `A` |
| `Nfkd` | NFKD: compatibility decomposition, the combining marks in canonical order |

Hangul syllables compose and decompose by their algorithm; a code point unassigned in the database
is left as it is. A string of ASCII characters only is in all four forms and is returned at once,
unexamined. The compatibility forms discard distinctions, so they are for comparing and matching
rather than for storing. [`avin.crypto.saslPrep`](/spec/system-library/#avincrypto) applies NFKC
as part of preparing a password.

```avin run
main()
  val composed = "caf\u{e9}"
  val decomposed = "cafe\u{301}"
  println(composed == decomposed) // false
  println(decomposed.normalize(Nfc) == composed) // true
  println(composed.normalize(Nfd).charCount) // 5
  println("\u{fb01}le \u{2460}".normalize(Nfkc)) // file 1
  println(composed.isNormalized(Nfc)) // true
  println(decomposed.isNormalized(Nfc)) // false
```

```text output
false
true
5
file 1
true
false
```

### Display width

`displayWidth` is the number of columns of a terminal, in a fixed-width font, a character or a
string takes, which is what lines text up in a table or a help screen; `charCount` is not, since a CJK
ideograph takes two columns and a combining accent none. A character on its own takes:

- 2 when it is East Asian Wide or Fullwidth: CJK ideographs, kana, Hangul syllables, fullwidth forms,
  and the emoji shown as pictures by default (`'😀'`);
- 0 when it is a nonspacing or enclosing mark (a combining accent, a variation selector), a format
  character (the zero-width space and joiner, the bidirectional marks), or a Hangul vowel or final
  that joins the syllable before it; the soft hyphen and the marks written before a number are
  shown, and take 1;
- 0 when it is a control character, U+0000 to U+001F and U+007F to U+009F, tab and newline included:
  where one moves the cursor is the terminal's business, not a width;
- 1 otherwise, the East Asian Ambiguous characters and unassigned code points included.

A string is measured cluster by cluster, as a modern terminal draws it, by the extended grapheme
clusters `graphemes` gives ([Grapheme clusters](#grapheme-clusters)). A cluster is as wide as its
first character, each character after it adding its own width, except that a variation selector 16
after an emoji makes it 2 (`❤️`, the keycap `1️⃣`), a skin tone makes an emoji 2, two regional
indicators are one flag of 2, and a pictograph a zero-width joiner joins adds nothing. A control
character is a cluster of its own, but for a carriage return and the line feed after it, which are
one. `truncateWidth` never cuts a cluster. The table is the Unicode Character Database's, version
17.0.0.

```avin
"hello".displayWidth          // 5
"日本語".displayWidth          // 6
"e\u{301}".displayWidth       // 1: an e and a combining acute
"👩🏽‍💻".displayWidth            // 2: a skin tone and a joined pictograph
"日本".padEndWidth(6) + "|"   // 日本  |
"日本語テキスト".truncateWidth(7)  // 日本語…
```

A formatted field's width counts these columns too, so `f"${name}%-10s"` lines up whatever `name`
is written in ([Strings and formatting](/spec/strings-and-formatting/)).

### Grapheme clusters

A character a reader sees may be several `char`s: an `e` and a combining accent, an emoji with a
skin tone, a family of pictographs joined by zero-width joiners, a flag of two regional indicators.
`graphemes` gives each such unit, an **extended grapheme cluster** as Unicode's text segmentation
(UAX #29) defines it, as a string of its own, and `graphemeCount` counts them. The rules are the
ones a regular expression's `\X` matches by, from the same Unicode Character Database 17.0.0
tables: a cluster also holds the jamo of one Hangul syllable, the spacing marks and conjunct
consonants of the Indic scripts, and a carriage return with the line feed after it. Joined, the
clusters are the string again.

```avin run
main()
  val coder = "👩🏽‍💻"
  println(s"${coder.charCount} ${coder.graphemeCount} ${coder.displayWidth}")
  println("e\u{301}🇫🇷x".graphemes.map(_.charCount))
  println("a\r\nb".graphemeCount)
  println("".graphemes)
```

```text output
4 1 2
[2, 2, 1]
3
[]
```

## unit

`unit` has the single value `()`. It is an ordinary type: it can be a type argument, a field, a
parameter, and a pattern. A function whose body is an indented block with no `=` and no result type
returns `unit`.

## Tuples

`(A, B, …)` is a tuple type of any arity, written and matched with parentheses: `(1, "one")`,
`(n, name) -> …`. Elements are read with `t.0`, `t.1`, numbered from 0; asked for `t._1` or
`t._2`, the error names the part to write (``(string, int) has no field `_2`; a tuple's parts are
numbered from 0, so write `.1` ``). Tuples are values with no identity and derive
`Eq`, `Hash`, `Ord`, `Display` and `Debug` when their elements do. A pair has `swap`, the pair
with its parts the other way round: `(1, "one").swap` is `("one", 1)`. A program adds methods to
tuples with an [impl](/spec/declarations/#impl) naming a tuple type built from its parameters,
`impl[A, B] (A, B)` or `impl[A] (A, A)`, and a module implements a trait of its own for every tuple
of an arity, `impl[A: Enc, B: Enc] Enc for (A, B)` ([Bounds](generics.md#bounds)).

A tuple has two parts or more. Parentheses around one value, type or pattern are that value, type or
pattern, and a comma after it, `(x,)`, is an error saying to leave it out.

Where a value fills the rest of a line, a tuple needs no parentheses: after `=` in a function, clause
or binding, after `return`, after `->` in a `match` arm, and as a line of a block, including its
last. Inside brackets and in the body of a one-line `if` or `while`, a comma separates other things,
so a tuple there is parenthesized, a `match` arm's one-line body inside brackets
[included](/spec/operators-and-control-flow/#match), and so is the last line of a block, a lambda's
body, when that line closes a bracket opened before the block
([continuation lines](/spec/operators-and-control-flow/#continuation-lines)).

```avin
divmod(a: int, b: int) -> (int, int) = a / b, a rem b

bounds(a: int, b: int) -> (int, int)
  if a > b then return b, a
  a, b
```

A tuple is taken apart by a binding (`val q, r = divmod(17, 5)`, `val (a, (b, c)) = t`), by a
[multiple assignment](/spec/operators-and-control-flow/#multiple-assignment), by tuple
patterns in `match` and in clauses, and by a lambda's parameters.

Where a function of one parameter whose type is a tuple of *n* elements is expected, *n* at least
two, a lambda of exactly *n* parameters takes the tuple apart: its parameters are the tuple's
elements, in order, each typed from its element. A lambda of one parameter takes the tuple whole,
as it would anywhere.

```avin
val xs = [1, 2, 3]
xs.zip(xs).forall((x, y) -> x == y)          // true
xs.zip(["a", "b", "c"]).map((n, s) -> s"$s$n") // [a1, b2, c3]
[((1, 2), 3)].map((p, z) -> p.0 + p.1 + z)   // [6]: an inner tuple is one element
map.filter((k, _) -> k != "skip")
```

- A parameter written with a type takes an element of that type, or of a narrower one as any
  lambda's parameter may, and its body sees the type written: `(a: Animal, n) -> …` over
  `(Dog, int)` pairs. A declared type the element does not fit is an error naming the element.
- An element the expected type leaves unknown, as in a generic function's `((A, B)) -> C` whose
  `A` and `B` nothing else fixes, takes its type from the parameter's declaration; one with neither
  is an error asking for the type.
- `_` takes an element and binds nothing. Each parameter is a `val`, as any lambda's is.
- It applies only where the lambda's parameters are not as many as the expected function's: a
  lambda of two parameters where `(A, B) -> C` is expected takes two arguments. Among overloads, a
  candidate that has a lambda take a tuple apart is chosen only where no candidate takes it as
  written, so `Map`'s `map((k, v) -> (v, k))` is its `(K, V) -> (L, W)` overload.
- A lambda whose parameters are as many as neither the function's nor the tuple's elements is an
  error naming both shapes: `expected a function of 1 parameter, (int, int), but this lambda takes
  3: a lambda takes that tuple as one parameter or as 2 parameters, one for each element`.

**A name takes the tuple apart too.** In the same place the name of a function, of a method
(`obj.m`, `Type.m`), of a class or of a variant with exactly *n* parameters is the function that
takes the tuple and calls it with the elements.

```avin run
data Expr
  Num(n: int)
  Sum(a: Expr, b: Expr)

add(a: int, b: int) -> int = a + b

main()
  println([1, 2].zip([3, 4]).map(add))
  println([(Num(1), Num(2))].map(Sum))
  println([1, 5].zip([4, 2]).map(max))
```

```text output
[4, 6]
[Sum(Num(1), Num(2))]
[4, 5]
```

- Each element is passed as an argument of a call is: it may be of a narrower type than the
  parameter, and a generic function's type arguments come from the elements. An inner tuple is one
  element.
- It applies only where the name does not fit as it is. Among the overloads of the name, and among
  those of the function called, a reading that takes the tuple apart is chosen only where none fits
  as written.
- Parameters are counted as they are for the name where a function of *n* parameters is expected: a
  default is not left out, a `using` section is filled where the value is made, and a
  [repeated parameter](/spec/declarations/#repeated-parameters) takes the elements left for it. A
  repeated parameter with none before it takes the tuple as one value where it can, so
  `pairs.foreach(println)` prints each pair, while `pairs.map(max)` is the larger of each.
- A value of a function type does not adapt, since its type says what it takes. For a function of
  two parameters `f.tupled` is the function of the pair, and the error says so:
  ``expected `((int, int)) -> _`, found `(int, int) -> int`; `f.tupled` takes the pair``. For
  more, write the lambda, `(a, b, c) -> f(a, b, c)`.

### Named tuples

A tuple's parts may have names: `(name: string, age: int)` is the type, `(name = "Ada", age = 36)`
the value, and `p.name` reads a part. It is a record with no declaration, for returning several
values and for rows.

```avin run
extent(xs: Vector[int]) -> (low: int, high: int) = (low = xs.min, high = xs.max)

main()
  val e = extent([3, 1, 2])
  println(e.high - e.low)
  println(e.0) // a part is still read by its position
  val low, high = e // and the tuple taken apart by position
  println(s"$low to $high")
```

```text output
2
1
1 to 3
```

- Every part has a name or none has, each name is written once, and `_` is none. A named tuple has
  two parts or more, as any tuple has. The names in a function type's parameter list are no part of
  it: `(a: int) -> int` is an error saying to write the types alone.
- **The names and their order are part of the type.** `(name: string, age: int)`,
  `(age: int, name: string)` and `(first: string, age: int)` are three types, and none is another.
- **A named tuple is a tuple of its parts' types**, with nothing to convert: it goes wherever
  `(string, int)` is expected, a `Vector` of them where a `Vector[(string, int)]` is, and what takes
  a tuple takes it, a lambda of two parameters or a trait's impl for pairs among them. The names are
  then forgotten.
- **A tuple gets names only where it is written.** `("Ada", 36)` written where
  `(name: string, age: int)` is expected is one. A tuple already made is not, since nothing says its
  parts are those: the error shows the conversion, `(name = t.0, age = t.1)`. Names written in
  another order than the type expected has are an error naming both, never a rearrangement.
- Names may be given a rule of their own: `type Range = (low: int, high: int) where self.low <=
  self.high` is a [predicate type](/spec/contracts/#ranged-and-predicate-types), and an
  [invariant](/spec/contracts/#invariants) or a `require` reads parts as `at.low`. The trap names
  each part it read, with its value.
- Two branches, or two elements of a collection, whose names differ agree on the tuple without them.
- A part's name comes before a method of the same name, as a field's does, so `(swap = 1, x = 2).swap`
  is `1`. A part that is a function is called as `p.f(x)`.
- **A pattern names the parts it wants**, in any order and as many as it needs:
  `(age = a) if a > 17`, `(name = "Ada", age = _)`. A pattern without names, `(n, a)`, takes every
  part by position. A name the tuple has no part of is an error listing those it has.
- `p with { age = 37 }` is a copy with that part changed.
- **The names are the compiler's alone; the value is the tuple.** `==`, the hash, the order,
  `Display` and `Debug` are the tuple's, so `(name = "Ada", age = 36)` displays as `(Ada, 36)`. Held
  as an `Any` it is a `(string, int)`, so a type pattern with names is an error where the value's
  static type does not already say them, and names tell no two things apart: two overloads may not
  differ in names alone, nor two members of a union, nor two impls of one trait, and an `impl` is for
  a type written without them. An override's parameters have the names of the method it overrides, and
  its result may add names to that method's.
- A type argument keeps its names while a program is checked, `Vector[(name: string, age: int)]`
  has elements with `name`, and a generic function is compiled once for the tuple, whatever its
  names. The shape of a `data` type or a class [describes](/spec/derivation/#shapes) a field's
  declared type with its names, for a codec to write; `typeOf`, which describes a compiled instance,
  has none.

### Patterns as lambda parameters

A lambda's parameter may be written as any pattern a `match` arm takes: a tuple nested to any depth,
a data type's or a variant's deconstruction, a literal, `_` inside it and `name @` around it. Names
and patterns mix in one list. A pattern parameter is always written inside the parentheses, even
alone: `((x, y)) -> …` takes one pair, and `(Point(x, y)) -> …` one point.

```avin run
data Point(x: int, y: int)

main()
  val path = [(0, 0), (1, 2), (4, 6)]
  println(path.zip(path.tail).map(((x0, y0), (x1, y1)) -> (x1 - x0, y1 - y0)))
  println([Point(1, 2), Point(3, 4)].map((Point(x, y)) -> x * y))
  println([(1, 10), (2, 20)].foldLeft((0, 0), ((sa, sb), (a, b)) -> (sa + a, sb + b)))
  val swap = ((a: int, b: string)) -> (b, a)
  println(swap((1, "one")))
```

```text output
[(1, 2), (3, 4)]
[2, 12]
(3, 30)
(one, 1)
```

- A lambda `(p) -> body` whose parameter is the pattern `p` is the lambda that takes its argument
  and evaluates `argument match { p -> body }`: the pattern's names are bound in the body and only
  there, shadowing names outside it, each typed from the part of the argument it matches, and a
  closure made in the body keeps them. Several pattern parameters are matched together, as a tuple
  of them in order. Where the expected function takes one tuple and the lambda has one parameter for
  each element, [each element is a parameter](#tuples), and a parameter there may be a pattern too.
- The parameter's type comes from the function expected, as a name's does. With none, a type written
  after the pattern declares it, `((a, b): (int, int)) -> a + b`, and so does a tuple pattern with a
  type on every name or `_` in it, `((a: int, b: string)) -> …`, which is then a declaration, held
  to an expected type as `(a: int)` is. In a pattern where some name has no type, `name: T` is the
  type pattern it is in a `match`. A pattern with no type known is an error asking for it:
  ``cannot infer the type of `(a, b)`; write it after the pattern, as in `((a, b): T) -> body`, or
  give each name in it its type``.
- The patterns must cover every value of the type they take, as a `match`'s arms must; patterns that
  do not are an error naming a value they miss: ``this lambda's pattern does not cover every Shape
  value, such as `Square(_)` ``. Take such a value apart with [clauses](#lambdas-written-as-clauses)
  or a [`match` function](/spec/operators-and-control-flow/#match-functions), which cover the rest.
- Without its parentheses a deconstruction before `->` reads as a call, and the arrow reports it:
  ``a lambda's parameter written as a pattern is in parentheses: `(Point(x, y)) -> …` ``.

### Lambdas written as clauses

A lambda may be written as **clauses**, one to a line, as a [function](/spec/declarations/#clauses)
is: each clause its parameters as patterns in parentheses, then `->` and a body, a guard
`| condition -> body`, or the head alone with an indented block of guards under it, where
`| _ -> body` always holds. The clauses stand on the lines after `=`, after a call's `(` or a comma
that ends its line, or after an infix method's name or a trailing call at the end of a line.

```avin run
data Shape
  Circle(r: int)
  Rect(w: int, h: int)

main()
  val shapes = [Shape.Circle(1), Shape.Rect(3, 4)]
  println(shapes.map(
    (Shape.Circle(r)) -> 3 * r * r
    (Shape.Rect(w, h)) -> w * h))
  println([Some(2), None, Some(5)].foldLeft(0,
    (sum, Some(n)) | n > 3 -> sum + 10 * n
    (sum, Some(n)) -> sum + n
    (sum, None) -> sum))
  val size: (int, int) -> string =
    (0, 0) -> "empty"
    (w, h)
      | w * h < 10 -> "small"
      | _ -> "large"
  println([size(0, 0), size(2, 3), size(5, 5)])
```

```text output
[3, 12]
52
[empty, small, large]
```

- The clauses are one lambda: `(p) -> a` then `(q) -> b` is `(x) -> x match { p -> a; q -> b }`, a
  clause with several parameters matching them together as a tuple, and a block of guards
  an arm for each guard, with that clause's patterns. A call tries the clauses in order and runs the
  first whose patterns match and whose guard holds; a closure made in a body keeps what the clause
  bound and what the lambda captured.
- Every clause takes as many parameters as the first, and at least one: ``every clause of a lambda
  takes the same number of parameters: the first clause takes 2 parameters, this one 1``.
- The parameter types come from the function expected, as any lambda's do, or from types written in
  the first clause, as a single pattern parameter declares its type: `(0: int) -> 0` then
  `(n) -> n * 2`. In a later clause `name: T` is a type pattern, as in a `match`. With no type known
  the lambda is an error asking for one, naming the first clause's pattern.
- The clauses must cover every argument, as a function's clauses and a `match`'s arms must. A
  guarded clause counts toward that only when one of its bodies has no guard, or `| _`: ``this lambda's
  clauses do not cover every Option[int] value, such as `Some(_)` ``. A clause the clauses before it
  already match is an error, ``this clause is never reached: the clause on line 4 already matches
  every argument it would``, and so is a body after one with no guard in the same clause.
- Every line of the lambda is a clause; a line that is not is an error. An indented block whose
  first line is one unguarded clause and that has no second clause is that one lambda, as it always
  was. On one line, lambdas separated by commas are separate arguments, never one lambda's clauses.
- Recursion goes through a named function: a lambda's own `val` is not in scope in its body.

## Function types

`(A, B) -> C` is the type of a function taking `A` and `B` and returning `C`; `() -> C` takes nothing.
A function taking one parameter may drop the parentheses: `int -> string`, `Option[T] -> bool`.
`(A) -> B` and `A -> B` are the same type. `->` groups to the right, so `int -> int -> int` is
`int -> (int -> int)`, a function returning a function; a function taking a function writes the
parameter in parentheses, `(int -> int) -> int`. A tuple parameter takes a second pair of
parentheses, `((A, B)) -> C`, since `(A, B) -> C` takes two parameters.

```avin
twice(f: int -> int, x: int) -> int = f(f(x))
adder(n: int) -> int -> int = x -> x + n // the result is a function type
val fs: List[int -> int] = [adder(1), adder(2)]
val add: int -> int -> int = a -> b -> a + b
```

The form works wherever a type does: parameters, fields, results, type arguments, tuple parts,
`val` annotations and supertypes. A result of function form needs no parentheses, since the
declaration's `=` ends it. A type pattern in a `match` arm is the exception: the arm's `->` follows
the type, so a function type there is written in parentheses, `f: (int -> int) -> body`.
Compiler messages print every function type with a parameter list, `(int) -> int`.
A by-name parameter type is written `-> T` inside a parameter list; see
[call-by-name](/spec/by-name/). Function types are traits: a class or trait may list a function type
among its parents after `:`, and a data type or class may name one in an impl, and its values are
then subtypes of that function type, callable as `value(args)` and usable wherever it is expected,
with no conversion. Such a type has an `apply` taking exactly the function type's parameters and
yielding its result or a subtype, and a call of the value as a function runs that `apply`.

```avin
class Shout: (string) -> string
    apply(s: string) -> string = s + "!"

data Lengths(extra: int)

impl (string) -> int for Lengths
    apply(s: string) -> int = s.charCount + extra

val f: (string) -> string = Shout()
["a", "b"].map(Lengths(1))      // [2, 2]
```

A function type in a parent list follows the variance rules of any parent: its parameters are
contravariant positions and its result a covariant one. A type is at most one function type,
counting those its superclass and traits are, and a built-in type is none. The core library's
collections are functions this way: a `Seq[T]` is an `(int) -> T`, a `Set[A]` an `(A) -> bool` and a
`Map[K, V]` a `(K) -> V` (see [collections](/spec/collections/#collections-as-functions)).

There is no arity limit.

**Functions compose.** The core library adds to every function of one parameter `f.andThen(g)`, the
function that runs `f` and then `g` on its result, and `f.compose(g)`, which runs `g` first; and to
every function of two parameters `f.tupled`, the function taking its two arguments as one pair,
which a function named where one of a pair is expected [needs not](#tuples). A
function type is a trait, so they reach every value that is a function of that shape: a lambda, a
reference to a function, a method value (of a method declared with a parameter list, one declared
with an empty list `()` only where a function type is expected; a
[parameterless method](/spec/declarations/#parameterless-methods) has none, and `() -> x.head` is the
function that reads one), and a value of a type naming a function type, a sequence or a map among
them. A type's own method of the same name and parameter types is found first. `f >> g` is
`f.andThen(g)` and `f << g` is `f.compose(g)`, methods of the same functions named by the shifts,
which on any type but the integers and bytes are free names
([methods named by symbols](/spec/operators-and-control-flow/#methods-named-by-symbols)): they bind
as `*` does and group to the left, so `f >> g >> h` runs `f`, `g`, `h` in turn and `h << g << f` is
the same function. Applying a function is the language's [pipe](/spec/operators-and-control-flow/#the-pipe),
`x |> f`. `identity`, in the prelude, is the function that gives back its argument, for passing where a
function is asked for and nothing should change.

```avin
val inc = (x: int) -> x + 1
inc.andThen(x -> x * 2)(3)              // 8
inc.compose((x: int) -> x * 2)(3)       // 7
((a: int, b: int) -> a + b).tupled((2, 3))   // 5
(inc >> (_ * 2))(3)                     // 8: the operand is a placeholder lambda
(inc << ((_: int) * 2))(3)              // 7
val slug = trim >> (_.toLower) >> (_.replace(" ", "-"))
[1, 2, 3].andThen(n -> n * 10)(0)       // 10: a sequence is a function of its index
[[1], [2, 3]].flatMap(identity)         // [1, 2, 3]
```

A program may add methods to function types the same way, with an
[impl](/spec/declarations/#impl) naming one: `impl[A] (A) -> A`, `impl[A, B, C] (A, B) -> C`. A
`@sendable (A) -> B` there adds only to `@sendable` functions.

**`@sendable` before a function type**, `@sendable (A) -> B`, makes the type of a function that may
run on any thread: it captures only sendable values and no `var`, and the code it runs reaches no
module-level mutable state ([threads](/spec/threads/#what-is-shared)). Such a type is `Sendable`, and
a plain function type is not, since it does not say what its values capture. Only a function type
may be marked; `@sendable int` is an error. A `@sendable (A) -> B` is a `(A) -> B`, with no
conversion, so it is passed wherever the plain type is expected and a vector of them is a vector of
the plain type; a plain function value is not a `@sendable` one. A lambda, a reference to a function
and a method value written where a `@sendable` function type is expected are made as one, and are
checked there as a thread's body is. Inside a function, a parameter marked
[`@sendable`](/spec/threads/#what-is-shared) that takes a function holds a `@sendable` function.

**A `val` declared with no type whose value is a lambda, a reference to a function or a method value
takes the `@sendable` function type where that value passes the same checks**: it captures only
sendable values and no `var`, and reaches no module-level mutable state. Otherwise it takes the plain
type. A local `val`, a local `lazy val` and a module-level `val` or `lazy val` are decided alike; a
`var` always takes the plain type, since it may be assigned another function. Values that use one
another are decided together, so a `val` capturing another such `val` is `@sendable` where both are.
Since the `@sendable` type is a subtype of the plain one, a `val` that takes it is used everywhere
the plain type was. Where one that keeps the plain type is used as a `@sendable` function, the error
is at that use, and names the `val`, the line it is declared on, and the capture or the module-level
state that keeps it plain. The mark so taken is not written, so it is not shown either: hover and the
interactive session give such a `val`, and `:type` of a function reference or a lambda, the plain
type, as a reader would write it; a type written `@sendable` is shown so, and a diagnostic about
sendability names the `@sendable` type it wanted.

```avin
val step: @sendable (int) -> int = (x) -> x + 1 // checked: captures nothing
val named: @sendable (int) -> int = double // checked: what `double` reaches
val plain: (int) -> int = step // a @sendable function is a plain one
val back: @sendable (int) -> int = plain // error: `plain`'s type does not say what it captures
adder(n: int) -> @sendable (int) -> int = (x) -> x + n
val inc = (x: int) -> x + 1     // @sendable (int) -> int: captures nothing
var count = 0
val add = (x: int) -> x + count // (int) -> int: captures a `var`
spawn(() -> inc(1))             // inc is captured as a sendable value
spawn(() -> add(1))             // error: it uses `add`, which is not `@sendable`: ... it captures `count`, a `var`
```

Two overloads that differ only in whether a function parameter is `@sendable` are the same
overload, as two that differ only in a by-name parameter are, since one lambda may be passed for
either. An override takes the parameter types of the method it overrides, the mark included, and
may yield a `@sendable` function where that method yields the plain type. Messages print the mark
as it is written, `@sendable (int) -> int`.

### Placeholder lambdas

A call's argument that holds `_` is a lambda: each `_` is a parameter of its own, in the order
written, and the argument is the body. A `val` or `var` with a declared type takes one the same way,
as does the body of a function with a declared result type, and each of its clauses' bodies. A
`val` or `var` with no declared type takes one when its value is a partial application, a call with
a `_` alone as an argument (see below).

```avin
xs.map(_ + 1)                 // xs.map(x -> x + 1)
people.map(_.name)            // people.map(p -> p.name)
xs.filter(0 < _ < 10)         // xs.filter(x -> 0 < x < 10)
xs.reduce(_ + _)              // xs.reduce((a, b) -> a + b)
people.sortBy(_.age)
xs.map(scale(_, 2))           // xs.map(x -> scale(x, 2))
orders.map(_.items.map(_ * 2))  // orders.map(o -> o.items.map(x -> x * 2))
val inc: (int) -> int = _ + 1
adder(n: int) -> (int) -> int = _ + n
```

- **A branch is a place of its own.** Where an `if`, a `match` or a block stands in one of these
  places, each branch of the `if`, each arm of the `match` and the block's last line is a place in
  turn, with the same rules, so a choice of functions reads as one:

  ```avin
  val key: (Request) -> string = by match
    "method" -> _.method
    "status" -> _.status.toString
    _ -> _.path
  xs.map(if up then _ + 1 else _ - 1)
  ```

  The condition, the subject, a guard and a block's earlier lines keep their own `_`, and so do an
  `if` or `match` anywhere else: `val f = if up then _ + 1 else 0`, with no declared type, is an
  error, and so is a function's body with no declared result. A branch may be a written lambda or
  any other value of the function type beside the placeholder ones.

- **The lambda is the nearest argument holding the `_`.** A `_` is found through operators of every
  precedence, member access and method calls on it, tuple parts (`(_, 0)`), `is`, a range's bounds,
  `with`'s base and a call's callee, so `_.name.byteLength + 1` is one lambda. Another call's
  argument is a lambda of its own: in `orders.map(_.items.map(_ * 2))` the first `_` is an order and
  the second an item. A name ending in `:` is written after its argument, so in `_ +: _` the first
  `_` is the element.
- **An operator's right operand is its method's argument.** An operator or an infix call is a
  method call, so a right operand written in parentheses of its own and holding `_`, where the
  method's parameter is a function type, is a placeholder lambda of its own, exactly as
  `xs.map(_.toLower)`'s argument is:

  ```avin
  val slug = trim >> (_.toLower) >> (_.replace(" ", "-"))
  inc << ((_: int) * 10)        // `<<`'s parameter type is not given by `inc`: write it
  xs.map(double >> (_ + 1))     // xs.map(double >> (x -> x + 1))
  cards exists (_.isEmpty)
  xs filter (_ > 0) map (_ * 2)
  ```

  The receiver's type decides, and it is known before the lambda around it only where the receiver
  reads none of that lambda's `_`s; so `xs.map(_ * (_ + 1))` is still one lambda of two
  parameters. Everything else reads as before: `xs.map((_ + 1) >> 2)` is one lambda around a
  shift (the operand `2` holds no `_`, and an integer's `>>` takes no function),
  `xs.map(100 / (_ + 1))` and `xs.reduce(_ max (_ + 1))` are one lambda each, an operand written
  without parentheses, `trim >> _.toLower`, is no lambda of its own, and the pipe's right operand is the
  function it calls already. A grouped `_` whose type the method's parameter does not give is the
  error asking for the lambda to be written out with a type.
- **A `_` that is a whole argument belongs to the argument around its call**: `xs.map(scale(_, 2))`
  is `xs.map(x -> scale(x, 2))`, and `apply2(scale(_, 2) + _)` is
  `apply2((a, b) -> scale(a, 2) + b)`. A lambda that would only call a named function with its
  parameters in order, `xs.map(double(_))`, is that function: it is an error saying to pass
  `double`, wherever `double` alone is accepted there. An object called through its `apply` is no
  function by its name, so `xs.map(grid(_))`, and `xs.map(self(_))` in its class, are lambdas; and a
  constructor's name is no function's, so `xs.map(Some(_))` is `x -> Some(x)`.
- **A lambda, a block, an `if`, a `match`, a collection literal and an interpolation keep their
  own `_`**: none of them is searched from around it, so `xs.map(n -> n + _)` is an error, as is any
  `_` outside the places above, `val y = x + _`; only an `if`'s branches, a `match`'s arms and a
  block's last line pass a place on. A `_` alone as a whole argument of a call
  that is itself no argument, `scale(_, 2)` as a statement, is an error too.
- **The parameters take their types from the function expected**, as any lambda's do, and their
  count must be its parameter count; a lambda of two `_`s where a function of one tuple is
  expected [takes the tuple apart](#tuples), so `xs.zip(ys).map(_ + _)` adds the pairs. A count
  that fits neither is an error naming both counts, and a `_` whose type nothing gives is an error
  asking for the lambda to be written out with a type. Overloads see the lambda as they see one
  written out: the number of `_`s picks among overloads of different counts.
- **A partial application needs no declared type.** `val add5 = add(5, _)` is a function: each `_`
  takes the type of the parameter it stands for in the callee, a function's or a method's, in any
  position and among named and defaulted arguments. A generic callee's type parameter must be fixed
  by the other arguments (`same(5, _)` of `same[T](a: T, b: T)` takes an `int`); one nothing fixes,
  `pair(5, _)` of `pair[A, B]`, is an error asking for the value's type to be declared. Of
  overloads, the arguments written must leave one candidate; where more than one fits, the call is
  ambiguous. The value is the call alone: `val g = add(5, _) + 1` and a function's body with no
  declared result are no lambda, and are errors.

  ```avin
  val add5 = add(5, _)          // (int) -> int
  val from1 = s.slice(1, _)     // (int) -> string
  val named = add(b = 1, a = _)
  ```
- Each `_` is used once, so a parameter read twice, or a parameter not read at all, is written as
  an ordinary lambda.

The other meanings of `_` are unchanged: a parameter `_ ->` or `(_, b) ->` binds nothing, a
pattern's `_` matches anything, `val _ =`, a discarded part `q, _ = …`, `for _ in`, a clause's `_`
argument, the last guard `| _ =`, the digit separator in `1_000`, and a name that begins with `_`,
such as `_offset`, which is an ordinary name.

### Partial functions

`PartialFunction[-A, +B]` is a core-library trait, and a subtype of `A -> B`: a function defined at
some values of `A` and not others. `isDefinedAt(a)` says whether it is defined at `a`; calling it,
`pf(a)`, at a value it is not defined at traps, and the trap names the program's call. `lift()` is
the total function `A -> Option[B]`, `None` where it is not defined; `applyOrElse(a, default)` is its
value at `a`, or `default(a)` where it is not defined; `pf.orElse(other)` is `pf` where it is
defined and `other` elsewhere. A [`match` with nothing before
it](/spec/operators-and-control-flow/#match-functions), written where a `PartialFunction` is
expected, makes one:

```avin
val half: PartialFunction[int, int] = match n if n rem 2 == 0 -> n / 2
half.isDefinedAt(3)           // false
half.applyOrElse(3, n -> n)   // 3
[2, 4].map(half)              // [1, 2]: a partial function passes where `int -> int` is expected
```

## Vector types

`[]T` is another way to write `Vector[T]`: the same type, in any position a type may stand.
`xs: []int`, `[][]int` (a `Vector[Vector[int]]`), `Option[[]string]` and `([]int, string)` all work,
and a program's entry point may be `main(args: []string)`. The element is a name or a parenthesized
type, so `[]int -> int` is a function taking a vector, `([]int) -> int`, and `[](int -> int)` is a
vector of functions. A type pattern in a `match` arm takes the form without parentheses,
`v: []int -> body`. There is no fixed-length `[N]T`; `[3]int` is an error, and `Array[T]` is the
fixed-length contiguous collection. Compiler messages print the type as `Vector[int]`.

## Any and Nothing

`Any` is the top type. Every reference type is a subtype of `Any`. A value type (built-ins, tuples,
`data`) converts to `Any` by boxing at the point of conversion; the box records the exact type, so a
`match` on an `Any` recovers the value.

```avin
describe(x: Any) -> string = x match
  s: string -> s"text $s"
  n: int -> s"number $n"
  _ -> "something else"

describe(42) // the int is boxed where it becomes an Any
```

A value converts to `Any` wherever one is expected of it, at a single site: an argument, a binding,
an assignment, a field, a result, a part of a tuple written out, or each branch of an `if` or
`match` expected to yield an `Any`. A tuple already made converts only where each part already is
what the wider tuple holds there: a part that is an object (a string, a `data` value, a tuple, an
instance of a class) is its own `Any`, so a `(string, int)` is a `(Any, int)`, and so is a `(P, int)`
for a data type `P`. A part that would need a box does not convert, since its layout differs and
boxing never happens inside a value already made: an `(int, int)` is not an `(Any, int)`, nor is a
`(bool, int)`. A tuple written out where the wider one is expected, `(n, 1)`, boxes its part there.

How a value is boxed is the compiler's choice, and invisible except in cost. A string, a tuple and a
`data` value are already objects whose header names their exact type, so they need no box; a
number, a `char`, a `bool` and `unit` get one. A tuple's type at run time is the type it was made
with: `(animal, 1)` with `animal: Animal` is an `(Animal, int)`, whatever class the animal is.

A value of a built-in type or a tuple converts the same way to a trait it implements, at the same
sites: `val shown: Vector[Display] = [1, "two", (3, 4)]`, `describe(d: Display)` called as
`describe(42)`. Calls through the trait reach the type's own implementation, and a type pattern
recovers the value: `d match n: int -> …`. An overload taking the value's own type is more specific
than one taking a trait it implements.

`==` and `!=` on an `Any` are decided at run time by the values' own types: values of one type
compare as that type does, by value or by identity, and values of different types are unequal (see
[equality](/spec/equality-and-memory/#equality)). `===` and `!==` need a side whose type is a class,
since an `Any` may hold a value with no identity: `x === obj` is defined, and `x === y` with both
`Any`s is an error (see [identity](/spec/equality-and-memory/#identity)). A type pattern recovers the
value's type, and with it the other comparisons that type has.

`Nothing` is the bottom type: the type of `return`, `break`, `continue` and a call to a function that
never returns. It is a subtype of every type, and an expression of type `Nothing` never produces a
value. An empty collection literal or `None` takes its type argument from context; where nothing
gives one, `[]` is a `Vector[Nothing]` and `None` an `Option[Nothing]`, while `{}`, whose type
argument is invariant, is an error asking for a type (see [inference](/spec/generics/#inference)).

A function's result is a covariant position, so a function whose result is `Nothing` is a function
of every result type: a named function, a lambda, a method value or any other value of type
`(A) -> Nothing` may be used where an `(A) -> R` is expected, and so may a `() -> () -> Nothing` where
a `() -> () -> R` is. It converts where it is written, in a declared type, an argument (also one
whose parameter type the other arguments decide), a result, a field, and the branches of an `if` or
`match` or the elements of a collection literal, which agree on the other function type; the value
is evaluated once, there. Its parameters still vary as a function's do: an `(Animal) -> Nothing` is a
`(Dog) -> string`, and a `(Dog) -> Nothing` is no `(Animal) -> string`. Inside another type it is
not converted, as a value of a value type is not: a `Vector[(int) -> Nothing]` is no
`Vector[(int) -> int]` ([proposed](/spec/decisions/#proposed)).

```avin
refuse(x: int) -> Nothing = fail(s"refused $x")

val f: (int) -> Option[int] = refuse
val g = if strict then refuse else (x: int) -> Some(x) // (int) -> Option[int]
```

## Union types

`A | B` is a value of `A` or of `B`, written in annotations and never inferred, made at a single
site as an `Any` is, and taken apart by a `match` that covers every member. `?` uses it to pass on
errors of several types: a function yielding `Result[T, IoError | ParseError]` may `?` either kind.
`|` binds more tightly than `->`, so `(A) -> B | C` returns a union. The rules are in their own
chapter, [union types](/spec/unions/).

```avin
describe(x: int | string) -> string = x match
  n: int -> s"number $n"
  s: string -> s"text $s"
```

## Type ascription

`(value: T)` gives a value the type `T` where it is written, with no conversion and no `val` to
hold it. It is checked exactly as the value of `val x: T = value` is, and the expression is of type
`T`:

- **A literal takes `T`**: `(3_000_000_000: long)`, `(255: byte)`, `(2.5: real)`, `(1: real)`, and
  any integer literal of any size for a type that
  [takes integers](#integers-meet-a-type-that-takes-them) (`(123456789012345678901234567890:
  BigInt)`, `(7: Cents)`) and any decimal literal for one that
  [takes decimals](#decimals-meet-a-type-that-takes-them) (`(0.1: BigDecimal)`). In an operation
  the ascribed operand decides the other's type: `(1: long) + 2147483647` is a `long`.
- **A value whose type its context decides is decided by `T`**: `(None: Option[string])`,
  `([]: List[int])`, `({}: Map[string, int])`, `(Ok(3): Result[int, string])`, and a lambda,
  `((x -> x * 2): int -> int)`, whose parameters take `T`'s.
- **A value of a subtype stands as one of `T`**: `(dog: Animal)`, `(Square(3): Shape)`,
  `([1, 2]: Iterable[int])`, `(Some(dog): Option[Animal])`, and a member of a union as the union,
  `(n: int | string)` ([union types](/spec/unions/)). `(x: Any)` is the value as an `Any`.
- **Nothing else is accepted.** An ascription never narrows (`(animal: Dog)`, `(u: int)` of an
  `int | string`: test the value with `is` or `match`) and never converts: `(n: long)` of an `int`
  `n` is an error that says to write `long(n)`, `(k: BigInt)` of an integer variable says
  `BigInt(k)`, a `real` is no `BigDecimal`, and a value of an unrelated type is refused. A literal
  that does not fit is refused as it is in a declaration: `(300: byte)`.
- **There is no `as` operator.** `n as long` is an error at the `as` that names the spelling that
  would be accepted: `long(n)` to convert an `int`, `(dog: Animal)` to ascribe a value that has the
  type already, and both for a literal the type takes, `long(3)` and `(3: long)`
  ([reserved words](/spec/declarations/#names)).

It is written as an item of a parenthesized list, so the `:` never meets another meaning: a group,
`(n: long)`; a tuple's part, `(1: long, "a")`; a call's argument, `f(None: Option[string], x)`, the
value of a named one included, `f(k = 1: long)`. The value before `:` is a whole expression and the
type after it a whole type, a function type included: `(a + b: long)`, `(f: int -> int)`. A
parenthesized list followed by `->` is a lambda's parameters, `(n: long) -> n`. A name followed by
`: int -> body` whose rest is no type is a lambda whose typed parameter lacks its parentheses, and
is reported so. At the start of a block's line, `name(x: T)` followed by `=`, `->`, an indented
block or a line of clauses declares a local function, as it always has; a call there with a name
ascribed is written with the ascription grouped, `retry((n: long))`, and a call followed by nothing
is a call, so `show(n: long)` on two lines calls `show` twice.

In a [placeholder lambda](#placeholder-lambdas), `(_: T)` is a parameter of type `T`:
`twice((_: long) * 3, 1)` passes `(x: long) -> x * 3`.

```avin
val big = (123456789012345678901234567890: BigInt) * 2
val none = (None: Option[string])
println(total(([1, 2, 3]: Iterable[int])))
println(describe((7: int | string)))
val n = 3
val m = (n: long)        // error: an ascription converts nothing; write `long(n)`
```

## Reference types and value types

Class instances, `object`s, arrays, buffers, closures and boxes are **reference types**: they live on
the garbage-collected heap and have identity. Built-in types, tuples and `data` types are **value
types**: they have no identity, and the compiler chooses their representation. See
[equality, identity and memory](/spec/equality-and-memory/).
