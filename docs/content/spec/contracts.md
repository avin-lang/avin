---
title: Contracts
summary: What a function requires and guarantees, types that narrow their base to a range or a rule, distinct types, invariants on classes and data types, and the attributes of ranged types and enumerations, all checked where they apply.
weight: 17
---

A contract is a rule written **once, where the thing it governs is declared**, which the compiler
then checks everywhere the rule applies. A function says what it needs of its arguments and what it
promises about its result; a type says which values of its base it admits; a class or a data type
says what stays true of its fields. When a rule is broken the program stops at the place that broke
it, naming the rule, rather than later, where the wrong value happens to matter.

```avin
type Percent = int within 0..100

data Span(lo: int, hi: int)
  invariant lo <= hi

scale(s: Span, p: Percent) -> Span
  require s.hi - s.lo < 1000000, "the span is too wide to scale"
  ensure result.lo == s.lo
  Span(s.lo, s.lo + (s.hi - s.lo) * p / 100)
```

A broken contract is a bug, so it is a [trap](/spec/errors/), never a value: the caller that passed
a negative width, the method that left a field out of step, the sum stored where its range does not
admit it. A failure a correct program can meet, input that may be malformed or a value read from
outside, is still a `Result` or an `Option`; each form below says how to ask without trapping.

Every clause has **one meaning**, the same whether a run checks it or a proof shows that it holds
([checking and proving](#checking-and-proving)). Contracts are checked in every build, at every
optimization level.

## Preconditions and postconditions

A function's contract is a block of **clauses at the head of its body**, before its first
statement. `require` states what the function needs on entry, `ensure` what it guarantees when it
returns:

```avin run
half(n: int) -> int
  require n >= 0, s"half of a negative number, $n"
  ensure result * 2 <= n
  ensure n <= result * 2 + 1
  n / 2

main()
  println(half(7))
  println(half(0))
```

```text output
3
0
```

`half(-1)` stops the program with ``requirement failed: half of a negative number, -1``, reported at
the clause and at the call that passed `-1`.

- **`require condition`** and **`require condition, message`** state a precondition. `condition` is
  a `bool` expression over the parameters, `self` and anything else in scope.
- **`ensure condition`** and **`ensure condition, message`** state a postcondition. In it, `result`
  is the value the function returns and `old(e)` is the value `e` had on entry.
- The message is a `string`, built only when the clause fails, so it may interpolate freely.
- Clauses come in any order and any number; each is checked separately, so a failure names the one
  that failed. They are written at the body's indentation, one per line, and a long condition
  continues on the next line as any expression does, on a deeper line that starts with its
  operator; its message follows the comma on the condition's last line.
- A clause stands only at the head of a body. After a statement it is an error, since a check made
  after part of the work is not a precondition; a check needed there is an
  [`assert`](#one-spelling), which is an ordinary statement. Each misplaced clause is reported where
  it stands, and the rest of the program is checked without it.
- A function with a contract has an indented body: a one-line `name(params) = expression` has no
  head to hold clauses, so a contract turns it into the indented form.

`require`, `ensure` and `invariant` are keywords only where they begin a clause, at the start of a
line in the places this chapter and [loops](/spec/verification/#loops) give, followed by a space and the condition. Everywhere else they
are ordinary names: a field `ensure`, a method `require(x)` and a local `invariant` stay legal. A
condition may begin with a sign, written against its operand: `require -5 <= n` is a clause, and
`require - 5` takes 5 from a value called `require`.

### `result` and `old`

`result` names the returned value in an `ensure` and nowhere else. In a function returning `unit`
it is `()`, and the postconditions speak of state instead. A parameter of a function with an
`ensure` clause may not be called `result`, which the clause would hide; a field called `result` is
reached as `self.result`.

`old(e)` evaluates `e` **on entry**, after the preconditions hold and before the body runs, and
keeps the value for the postconditions:

```avin
class Counter(private var n: int)
  invariant n >= 0

  bump()
    ensure n == old(n) + 1
    n += 1

  reset() -> int
    ensure n == 0
    ensure result == old(n)
    val before = n
    n = 0
    before

  def count -> int = n
```

- `e` reads what the clause could read on entry: the parameters, `self`, fields and module values.
  It may not hold `result`, another `old`, or a variable of the clause's own: a quantifier's, or the
  parameter of a lambda around the `old`.
- **`old` keeps a value, never a copy of an object.** `old(items)` of a `Buffer` is the same buffer,
  so a postcondition comparing it with `items` compares the buffer with itself. A clause states what
  it needs as a value: `old(items.length)`, `old(items.toVector)`. Where `e` is of a type whose
  values change in place (a class with a `var` field, a `Buffer`, an `Array` and the other mutable
  collections), the compiler warns and names the measure to take instead.
- Every `old` of a function is evaluated on every call, whichever return is taken later, in the
  order the clauses are written.
- `old` is a keyword only directly before `(` inside an `ensure` or a [loop's
  clause](/spec/verification/#loops); elsewhere it is an ordinary name, and inside one a function named `old` is reached through its module.

### When the clauses run

1. The arguments are evaluated, defaults included, and bound to the parameters.
2. The preconditions are checked, top to bottom. The first that fails traps.
3. Each `old(e)` is evaluated.
4. The body runs.
5. On every way out of the body, falling off its end, a `return`, and `?` taking its failure arm,
   the body's [deferred statements](/spec/operators-and-control-flow/#defer) run first, and then the
   postconditions are checked, top to bottom, against the value about to be returned. The caller
   sees the state the clauses saw.

A trap inside the body, a clause's own trap included, ends the call as any trap does: no deferred
statement runs and no postcondition is checked.

**A function returning a `Result` guarantees something about each arm.** `result` is the whole
`Result`, and the failure arm leaves through the clauses as the success arm does:

```avin
readPercent(text: string) -> Result[Percent, string]
  ensure result match
    Ok(p) -> p.name == text.trim
    Err(_) -> true
  val n = text.trim.toIntOption.okOr("not a number")?
  Percent.from(n).okOr("not between 0 and 100")
```

A precondition is the caller's obligation, so it is never a way to report bad input: input from
outside is checked into a `Result`, and the function that receives the checked value states its
precondition or takes a [ranged type](#ranged-and-predicate-types) that carries it.

### Declarations without a body

A declaration with no body takes its contract as an indented block that holds **only clauses**. That
block is not a body, so the declaration keeps its meaning: a function defined by clauses, an
abstract method or trait member, and a [Sysl binding](#bindings) each carry a contract this way:

```avin run
factorial(n: int) -> long
  require 0 <= n <= 20, "the factorial overflows a long past 20"
  ensure result >= 1
factorial(0) = 1
factorial(n) = long(n) * factorial(n - 1)

trait Queue[T]
  def size -> int
  push(x: T)
    ensure size == old(size) + 1
  pop() -> T
    require size > 0, "pop from an empty queue"
    ensure size == old(size) - 1

class Stack(private var items: List[string]): Queue[string]
  override def size -> int = items.length
  override push(x: string)
    items = x :: items
  override pop() -> string
    val top = items.head
    items = items.tail
    top

main()
  println(factorial(20))
  val q: Queue[string] = Stack(List.empty())
  q.push("a")
  q.push("b")
  println(q.pop())
  println(q.size)
```

```text output
2432902008176640000
b
1
```

A function defined by clauses checks its preconditions before the clauses are matched and its
postconditions after whichever clause ran. `Stack` writes no clause of its own: its `push` and `pop`
take the trait's ([inheritance](#inheritance)), so a `pop` from an empty `Stack` stops the program
with ``requirement failed: pop from an empty queue``.

### One spelling

A precondition is written one way, as the clause. No function is named `require`, so a check made
part way through a body is an [`assert`](/spec/errors/), which says it is a check at that point and
not a promise about what the function is given.

`require(n >= 0)` or `require(n >= 0, "negative")` written at the head of a body is refused with
the clause to write, `require n >= 0` or `require n >= 0, "negative"`; the compiler still reads it
as that clause, so the rest of the function is checked, and `avin fmt` rewrites it. A part that
spans lines, or a condition that starts with a sign, keeps its parentheses: `require (-n < 0)`.
Anywhere else a call of `require` that the program does not declare is refused, naming `assert`.

`require` stays a contextual word: a program's own function, method, field, parameter or local
named `require` is called and read as any other name. At the head of a body a bare `require(…)` is
the clause, so a method of that name is called there as `self.require(…)`.

### Tail calls

A call is in [tail position](/spec/declarations/#tail-calls) only when nothing is left to do after
it, and the postconditions of the calling function are something left to do. So **a function with
an `ensure` clause does not loop its self calls**: each call checks its own postconditions with its
own parameters and its own `old` values, which a loop would overwrite. `@tailrec` on such a function
is an error naming the clause. Preconditions do not stop a loop, since they are checked at the start
of every pass, and nor does a [`variant`](/spec/verification/#recursion), which is checked before the
call. The usual shape keeps the loop in a local function and the guarantee on the function
that calls it:

```avin run
sumTo(n: long) -> long
  require n >= 0
  ensure result == n * (n + 1) / 2
  @tailrec
  go(i: long, acc: long) -> long = if i == 0 then acc else go(i - 1, acc + i)
  go(n, 0)

main()
  println(sumTo(100))
  println(sumTo(1000000))
```

```text output
5050
500000500000
```

A method takes its postconditions from what it overrides too ([inheritance](#inheritance)), so
`@tailrec` on an override of a member with an `ensure` clause is refused the same way.

### Local functions and lambdas

A local function takes a contract as a top-level one does. A lambda takes none: a function value
with a contract is a local function named and passed.

## What a contract may say

A clause, a type's `where` predicate, an invariant and the operand of `old` are **contract
expressions**. A contract expression states a fact; it does not do work, so it may not:

- assign (`=`, `+=` and the other compound assignments) or declare a `var`;
- hold a statement loop (`while`, `for`, `loop`, `do … while`), `return`, `break`, `continue`,
  `yield`, `defer` or `?`;
- start a thread, send a message or block (`spawn`, `tell`, `ask`, a channel's operations).

It may read anything in scope, call functions and methods, build values, use `if` and `match` as
expressions, and pass lambdas (`items.forall(x -> x >= 0)`). A call it makes should depend only on
its arguments and change nothing; a clause that calls a function with an effect has that effect
each time the clause is checked, in the order the checks run, and a proof
([checking and proving](#checking-and-proving)) will not rest on it. A contract expression that traps
(an index out of range, an overflow) stops the program there, as any expression does, and the report
[names the clause](#a-trap-in-a-clause).

## Inheritance

A method's contract is part of its type, so a call through a superclass or a trait means what the
superclass or trait says, whichever implementation runs.

- **Preconditions are inherited and never changed.** An override, a class's method implementing a
  trait member, and an `impl`'s method take the preconditions of the declaration they implement, and
  declare none of their own: a stronger one would refuse a call the supertype allows, and the caller
  wrote its call against the supertype.
- **Postconditions are inherited and may be added to.** An implementation's own `ensure` clauses are
  checked after the inherited ones; it may promise more, never less.
- **A member that implements two declarations takes preconditions from at most one.** Where two
  traits, or a superclass and a trait, each give the member preconditions, the member is an error
  naming both: a call through either type would meet the other's.
- **Invariants accumulate.** A subclass has its superclass's invariants and its own; an
  implementation of a trait has the trait's.

```avin
abstract class Shape
  scale(by: real) -> Shape
    require by > 0.0
    ensure result.area() >= 0.0
  area() -> real

class Square(side: real): Shape
  invariant side >= 0.0
  override scale(by: real) -> Square
    ensure result.side == side * by
    Square(side * by)
  override area() -> real = side * side
```

`Square.scale` is checked against `by > 0.0` on entry, and against both postconditions on the way
out, whether it is called on a `Square` or a `Shape`.

## Ranged and predicate types

A **ranged type** narrows a number type or `char` to an interval, and a **predicate type** narrows any
type to the values that satisfy a rule:

```avin run
type Percent = int within 0..100
type Slot = i8 within 0..<8
type Unit = real within 0.0..1.0
type Lower = char within 'a'..'z'
type Even = int where self rem 2 == 0
type Name = string where not self.isEmpty and self.charCount <= 64
type Teen = Percent within 13..19
type Port = int within 1..65535 where self != 0

main()
  val p: Percent = 40
  println(p)
  println(Slot.contains(8))
  println(Unit.from(0.5))
  println(Lower.contains('Q'))
  println(Even.from(7))
  println(Name.contains(""))
  println(Teen.admit(12))
  println(Port.from(8080))
```

```text output
40
false
Some(0.5)
false
None
false
Err(12 is out of range for Teen (13..19))
Some(8080)
```

- **`type Name = Base within lo..hi`** admits the values from `lo` to `hi`, both included;
  `within lo..<hi` leaves `hi` out. The base is an integer type, `char`, `real`, a
  [distinct type](#distinct-types) of one of these, or another ranged type, whose interval the new
  one must lie inside. `lo` and `hi` are constants of the base: literals,
  negation and arithmetic of literals (`+ - * / rem mod div`, each meaning what it does at run
  time), and the base's `MinValue` and `MaxValue`. A bound whose arithmetic would trap, by a zero
  divisor or an overflow, is not a constant. An empty interval is an error. `NaN` lies in no interval.
- **`type Name = Base where predicate`** admits the values for which `predicate`, a contract
  expression of type `bool`, is true. In it, `self` is the value tested. The base is any type an
  opaque type's representation may be.
- Both may be written, `within` first. A value is admitted when it is in the interval and then
  satisfies the predicate, which is not evaluated for a value outside the interval.
- A ranged or predicate type takes no type parameters, no annotations and no `derives` clause, and
  its name follows the rules for a [type alias](/spec/declarations/#type)'s.
- **`within` and `where` are keywords only in a `type` declaration, after its base**, where they
  begin the interval and the predicate. Everywhere else they are ordinary names, so a function
  `within(timeout)`, a field `where` and a named argument `within = 3` stay legal.

The **root** of a ranged or predicate type is the first type down its chain of bases that is
neither: `int` for `Percent` and for `Teen`, `string` for `Name`. Its operations are the root's.

### A narrower type of the same values

A ranged or predicate type is a **subtype of its base**: a `Percent` is an `int`, laid out as one,
and passes wherever an `int` is expected with no conversion and no check. That holds where the
language itself asks for an integer too: a `Percent` is a range's bound, so `for i in 1..p` counts
`int`s and `0..p` is a `Range`, whatever the interval of `p`; and where a type argument has to be an
[`Integer`](/spec/types/), which a ranged type is not, it is taken as the root. The other way is a
check, made **where a value enters the narrower type**:

- **A binding with the type**: `val p: Percent = n`, and every assignment to a `var` of it.
- **An argument** passed to a parameter of the type, a type argument's included: `addOne(n)` on
  a `Buffer[Percent]` checks `n`.
- **A return** from a function whose result is the type, and the value of a lambda expected to
  yield it.
- **An assignment to a field** of the type, and a constructor's argument for one.
- **A conversion**, `Percent(n)`, which says the check is meant where no expected type would. A
  conversion from another type converts to the root first: `Percent(x)` of a `long` is
  `Percent(int(x))`, each step checked.

At each, a value not admitted traps, as `i8(300)` traps. Entering a narrower type from a wider ranged
one is the same check (`Percent` to `Teen`); a value already of the type, or of a narrower one, is
not checked again. A single value is narrowed, never a collection or a function holding them: a
`Vector[int]` is not a `Vector[Percent]`, and the error names `v.map(n -> Percent(n))`.

- **A literal is checked where it is written.** `val p: Percent = 40` needs nothing at run time, and
  `val q: Percent = 140` is an error, as a literal too wide for its type is; so is a character
  literal, `'Q'` where a `char within 'a'..'z'` is expected. A value expected as a ranged type passes
  it on to the parts that yield it, the branches of an `if`, the arms of a `match`, a block's last
  value and a loop's `break`, so `val z: Percent = if c then p else 140` refuses the `140` where it
  is written. A predicate type's literal is checked when the program runs, since its predicate is
  code.
- **`Percent.from(n)`** answers `Some(p)` or `None`, **`Percent.contains(n)`** a `bool`, and
  **`Percent.admit(n)`** `Ok(p)` or `Err` of the reason the trap would give (`"140 is out of range for
  Percent (0..100)"`), so a program meeting a value from outside asks without trapping. A value that
  may be out of range in a correct program is asked about this way; a binding that traps is for a
  value the program's own logic keeps in range. Each may be called infix, `Percent contains n`, and
  is a function where one is wanted, as the conversion is: `ns.map(Percent.from)`,
  `ns.map(Percent)`.
- **Widening needs nothing, and may be written**: `int(p)` converts a `Percent` to its root and
  never checks, and the ascription `(p: int)` says the same where only the type is wanted, as in
  choosing an overload.

### Arithmetic yields the root

**An operation on a ranged or predicate value is its root's, and yields the root**: `p + q` of two
`Percent`s is an `int`, computed and checked as any `int` sum is. The range is checked only where the
result enters a `Percent`, so ordinary arithmetic that passes through larger values never traps:

```avin run
type Percent = int within 0..100

withTip(bill: int, tipPercent: Percent) -> int
  bill * (100 + tipPercent) / 100

raise(p: Percent, by: int) -> Percent = p + by

main()
  println(withTip(2000, 15))
  println(raise(40, 50))
  println(Percent.admit(60 + 50))
```

```text output
2300
90
Err(110 is out of range for Percent (0..100))
```

`raise(60, 50)` would trap, as the `Err` above says: the sum `110` is an `int`, and it is checked only as
it enters the `Percent` that `raise` answers.

- The root's own checks still apply, so an `int` overflow is an overflow. A wrapping or saturating
  operator (`+%`, `+|`) wraps or saturates within the root.
- Operands of different ranged types, or one and a value of the root, meet in the root: `p + t` of a
  `Percent` and a `Teen` is an `int`, and so is `p + n`. Operands whose roots differ are mixed as the
  roots are.
- **A compound assignment is an assignment**: `p += n` with `p` a `Percent` var is `p = p + n`, the sum
  computed in the root and checked as it enters `p`, whatever type `n` has. It never converts `n` alone,
  which a negative step would fail. The same holds of a field, `item.discount -= 5`. `p++` and `p--`
  are `p += 1` and `p -= 1`, the new value checked as it enters, so `p++` traps at the interval's end.
- A predicate type is the same: `e + 2` of an `Even` is an `int`, and `val f: Even = e + 2` checks the
  predicate.
- Comparison, equality and hashing are the root's.
- In generic code an operation's type is the type parameter's, so at `T` = `Percent` the sum of two
  `T`s enters `Percent` and is checked, as a [trait member answering
  `Self`](#generics-collections-and-unions) is.
- A ranged `real` admits no `NaN`, so a `NaN` entering one traps.

### Types, patterns and coverage

A ranged or predicate type is a type at run time, as every type is, and a test of it never lies.
`n is Percent` asks whether `n` is admitted; a type pattern `p: Percent` matches an admitted value and
binds it as a `Percent`, whatever static type the value matched had:

```avin run
type Percent = int within 0..100

describe(n: int) -> string = n match
  p: Percent -> s"$p%"
  _ -> "out of range"

main()
  println(describe(40))
  println(describe(140))
```

```text output
40%
out of range
```

- A value boxed as an `Any` or a trait's value is a value of its root there, whichever way it came in:
  written, out of a union, a field or a collection, or in generic code. An `Any` holding a `Percent`
  equals one holding the same `int` and hashes alike, and is matched by `p: Percent` and by `n: int`;
  an `Any` holding an `int` is matched by `p: Percent`, and by a union with `Percent` a member, exactly
  when the `int` is admitted. A type test in generic code whose type parameter is `Percent` asks the
  same.
- As two `Any`s, an `Option[Percent]` and an `Option[int]` holding equal values are equal, as they are
  compared directly, and so are two values of any types that differ only by a ranged or predicate type
  where the other has its root: a tuple's part, or a covariant type argument. The exception is a type
  with a field whose type is a union naming that parameter, which each instance lays out in its own
  way: its values are equal only to values of the same instance.
- **A `match` on a ranged type covers its interval, not its base's.** Literal, range and comparison
  patterns are checked for coverage against `lo..hi`, so these arms are complete, and a missing
  value is named as any missing case is:

  ```avin
  type Grade = int within 0..100

  letter(g: Grade) -> char = g match
    90..100 -> 'A'
    80..<90 -> 'B'
    g >= 60 -> 'C'
    _ -> 'F'

  pass(g: Grade) -> bool = g match
    g >= 60 -> true
    0..50 -> false
  // error: this `match` does not cover every `Grade` value, such as `51`
  ```

- A pattern no admitted value matches is unreachable, and an error: `150 -> …` on a `Grade` says
  `` this pattern never matches: `150` is not a Grade (0..100) ``.
- A predicate type adds nothing to coverage: a `match` on an `Even` is checked as one on an `int`,
  since what a predicate admits is not known to the checker; so does a precondition, but for the
  simple forms below.

**A simple precondition narrows the clauses' coverage.** A function defined by clauses checks its
preconditions before its clauses are matched, so an argument a `require` refuses never reaches
them, and the clauses need not take it. The checker reads a fixed set of forms over a parameter the
clauses match:

- `p.nonEmpty` or `not p.isEmpty` on a `List` or another sequence refuses the empty one, `[]`;
- a comparison of an integer, `byte` or `char` parameter with a literal, `n >= 0`, `n != 0`,
  `'a' <= c <= 'f'`, chained or not and with the literal on either side, refuses the values on its
  other side, as a ranged type's interval does;
- `and` joins any of these, and several `require` lines combine.

```avin run
maxOf(xs: List[int]) -> int
  require xs.nonEmpty, "maxOf of an empty list"
maxOf([x]) = x
maxOf(h :: t) = if h > maxOf(t) then h else maxOf(t)

digitName(n: int) -> string
  require 0 <= n <= 2
digitName(0) = "zero"
digitName(1) = "one"
digitName(2) = "two"

main()
  println(maxOf([3, 9, 4]))
  println(digitName(1))
```

```text output
9
one
```

Every other condition refuses nothing coverage can see, exactly as if it were not there: a call,
`or`, `not` around a form, a comparison with a named constant or with an expression of the
parameter, a relation between two parameters, `xs.length > 0`, and every `ensure`. A string has no
case for coverage to remove, so `s.nonEmpty` changes nothing for clauses over a `string`. The
precondition still runs: `maxOf([])` stops the program with
``requirement failed: maxOf of an empty list`` before any clause is tried. A `match` in a body is
not narrowed by the function's preconditions.

### Generics, collections and unions

- A ranged or predicate type is a type argument like any other: a `Vector[Percent]` holds `Percent`s,
  laid out as `int`s, and a `Vector[Percent]` is a `Vector[int]` where `Vector`'s parameter is
  covariant. Adding an `int` to a `Buffer[Percent]` checks it, as passing it to any `Percent`
  parameter does.
- **One whose root is a reference varies as its root does**: `Any`, a string, a tuple, a function, a
  data type, a class or a trait. With `type Name = string where self.nonEmpty`, a `List[Name]`
  is a `List[Any]` and a `List[Name | Dog]`, a `() -> Name` a `() -> string`, and a `(string) -> int` a
  `(Name) -> int`; with a `Good` over the class `Dog`, a `List[Good]` is a `List[Animal]`. The values
  are the root's own, so nothing is converted, and a match on one tests what it would on the root's.
  Nothing wider is seen as the narrower type: a value given to a `(Name) -> int` is checked, whatever
  function it is. One over a number, a `char`, a `bool` or an [opaque
  type](/spec/declarations/#opaque-types) is no `Any` inside another type, as its root is none.
- A generic function is compiled for each instance, so at `T` = `Percent` a value its arithmetic
  gives back as a `T` enters `Percent` and is checked.
- **It conforms to every trait its base conforms to, through the base's impls**, and takes no trait
  impl of its own, since a value tested as its base must behave as its base. That holds of a base of
  any kind, a data type or a class as well as a number: where `Point` derives `Ord`, a `Vector` of
  `type Diagonal = Point where self.x == self.y` has `sorted`. A trait member that
  answers `Self` answers the base's value, which is checked against the narrower type on the way out:
  `Month.zero` with `type Month = int within 1..12` traps, since `int`'s zero is `0`. A trait that
  writes `Self` inside another type, as `static fromText(s: string) -> Option[Self]` does, would hand
  out the base's values unchecked, so the type does not conform to it, nor to a trait requiring it;
  such a static member called on the type itself answers the root's type. An
  `impl` that adds methods, with no trait, is allowed; it adds no [operator
  method](/spec/operators-and-control-flow/#operator-methods), since the operators are the root's.
- In a union, a ranged or predicate type is absorbed by its base as any subtype is: `Percent | int`
  is `int`, an error naming the type to write; `Percent | string` keeps both, and is
  an `int | string` where one is expected.
- Values that must agree on one type agree on the nearest type both chains of bases share: the
  branches of an `if` and the arms of a `match`, a collection literal's elements and two arguments
  given one type parameter. `if c then month else month + 12` is an `int`, a `Teen` and a `Percent`
  agree on `Percent`, and a literal beside a ranged value is a value of the root, so
  `if c then month else 500` and `pick(month, 500)` for `pick[T](a: T, b: T) -> T` are `int`s. The
  same holds where the types are read out of a value, `Option[Month]` and `Option[int]` agreeing on
  `Option[int]`, and of a lower-bounded type parameter: `Percent.from(n).getOrElse(0)` is an `int`.
- A [refined variant](/spec/refined-variants/)'s result does not name a ranged or predicate type
  (`Small -> Expr[Percent]` is refused): what such a type admits is a property of a value, which a
  match arm cannot learn from a variant. Its fields may be of one.

## Distinct types

**`distinct type Name = Base`** makes a new type with the base's layout and the base's behaviour,
which never mixes with the base or with another distinct type of it:

```avin run
distinct type Meters = real
distinct type Seconds = real
distinct type OrderId = long

speed(d: Meters, t: Seconds) -> real = d.repr / t.repr

main()
  val run = Meters(4200.0) + Meters(800.0)
  println(run)
  println(run * 2.0)
  println(run / Meters(2000.0))
  println(speed(run, Seconds(1500.0)))
  println(OrderId(41) + 1)
```

```text output
5000
10000
2.5
3.3333333333333335
42
```

`speed(Seconds(1500.0), run)` is refused: ``expected `Meters` for `d`, the first argument of
`speed`, found `Seconds` ``.

- **It is a type apart.** A `Meters` is not a `real` and a `real` is not a `Meters`; neither converts
  implicitly, in either direction, anywhere.
- **Its representation is public.** `Meters(r)` makes one from a `real`, and `m.repr` is the `real`
  inside, in every module.
- **Its base is a built-in value type**: a number, `string`, `char`, `bool` or `byte`, or another
  distinct type of one, whose number is then its scale factor. A type apart over a data type, a class
  or a collection is an [opaque type](/spec/declarations/#opaque-types).
- **It keeps its base's traits**: equality, hashing, ordering, `Display` and `Debug` are the base's, so
  a `Meters` prints as its number and is a key of a `Map`. A trait member answering `Self` answers a
  `Meters`, so generic code bounded by `Add` totals `Meters`. The traits whose members would do
  arithmetic the table below refuses are not kept: `Mul`, `Div` and `Numeric` of a number, and every
  arithmetic trait (`Add`, `Sub`, `Rem`, `Neg`, `Semigroup`, `Monoid`) of any other base; nor is a
  trait that requires one of those, so no distinct type is a `Semiring` or any structure above it
  ([algebraic structures](/spec/generics/#algebraic-structures)), and a distinct type of a base with
  no arithmetic is no `Group`.
- **A number base keeps the arithmetic that keeps the quantity**, and nothing that would change it
  silently:

  | Operation | Yields |
  |---|---|
  | `a + b`, `a - b`, `a rem b`, `a mod b`, `-a`, of two `Meters` | `Meters` |
  | `a * k`, `k * a`, `a / k`, with `k` of the base | `Meters` |
  | `a / b` of two `Meters` | the base: a ratio, `real` |
  | `a * b` of two `Meters`, `k / a`, `a + k`, a `Meters` with a `Seconds` | an error |

  A literal operand of `+`, `-`, `rem`, `mod` or a comparison takes the type (`run + 200.0`); of `*` or `/` it
  is the base, a scale factor (`run * 2.0`, `run / 4.0`). The wrapping and saturating forms follow
  their plain operator, an integer base's bitwise operators are kept among values of the type as `+`
  is, and a shift's count is an `int` as always. A compound assignment is the operation and an
  assignment, so `run *= 1.5` is legal and `run /= other` is an error, since a ratio is no `Meters`.
- **An impl may add the arithmetic between units.** An impl adding methods to a distinct type may
  declare [operator methods](/spec/operators-and-control-flow/#operator-methods) whose operand is of
  any other type the program declares, another distinct type included, yielding what the impl says:

  ```avin
  distinct type MetersPerSecond = real

  impl Meters
    /(t: Seconds) -> MetersPerSecond = MetersPerSecond(repr / t.repr)
  ```

  A method of an operator the table already answers for its operand, `/` taking a `Meters` or a
  `real`, is an error: the built-in arithmetic of a distinct type is never replaced.
- **It carries no `within` or `where` of its own.** A range or a rule on a distinct quantity is a
  [ranged or predicate type](#ranged-and-predicate-types) over it, so arithmetic still yields the
  distinct type with nothing to trap in between, and the range is checked where a value enters the
  narrower one:

  ```avin
  distinct type Celsius = real
  type BodyTemp = Celsius within 30.0..45.0

  record(t: BodyTemp) -> BodyTemp = t + 0.5
  ```

  A distinct type's base is not itself a ranged or predicate type, for the same reason.
- Its other methods are the ones its impls give it. An impl adding methods may be written in any
  module; an impl of a trait the base does not have is written in the type's module, even when the
  trait is another module's. A trait the base has is never implemented again, whether the type keeps
  it or leaves it out for its arithmetic: `impl Ord for Meters` and `impl Mul for Meters` are errors.
- Its operator methods are the ones its table does not answer, in an impl of a trait too. The prefix
  `-` and `+` of a number base and `~` of an integer base are the table's; `not`, and the others on any
  other base, may be methods taking no argument. Every distinct type orders its own values as its base
  does, so an ordering method takes another type, `<(f: Feet) -> bool` on `Meters`, and a link of a
  [comparison chain](/spec/operators-and-control-flow/#comparison-chains) calls it. An integer base's
  `&`, `|` and `^` between its values and its shifts by an integer count are the table's too.
- It takes type parameters as an opaque type does, which tell values apart by type alone
  (`distinct type Id[T] = long`), and no `derives` clause: what it has, it has from its base.
- A value boxed as an `Any` names the distinct type, never the base, so a type pattern for the base
  does not match it.
- `distinct` declares a distinct type only before `type` and a name; anywhere else it is an ordinary
  name.

### Distinct and opaque

An [opaque type](/spec/declarations/#opaque-types) is the distinct type whose representation only its
module sees. The two differ in what they share:

| | `distinct type` | `opaque type` |
|---|---|---|
| Layout | the base's | the representation's |
| Mixes with the base | never | never |
| `Name(r)` and `x.repr` | in every module | in the declaring module only |
| The base's traits | kept | none; its impls give it its traits |
| The base's arithmetic | what keeps the quantity | none; its impls give it its operators |
| `within` and `where` | on a ranged or predicate type over it | allowed |

An opaque type may carry `within` and `where`, since every value of it is made by `Name(r)`, one its
operator methods yield included, and then **`Name(r)` checks them** in the module
that declares it: with `opaque type Port = int within 1..65535`, `Port(n)` traps there where `n` is
`0`, and `Port(0)`, a literal, is an error where it is written, so a module that hands out `Port`s
cannot hand out a bad one by mistake. A generic opaque type's predicate is checked at each type
argument, as in `opaque type NonEmpty[T] = Vector[T] where not self.isEmpty`. Nothing else about an
opaque type changes: a `Port` is not an `int`, and has no `from`, `contains` or `admit` but what its
module gives it.

## Invariants

An **invariant** states what is true of every value of a type whenever code outside the type can see
it. It is written as `invariant condition` or `invariant condition, message` among the members of a
data type, a class or an actor, and reads the fields by their bare names and the value as `self`.

### On data types

A data value never changes, so its invariant is checked **each time a value is made**: by its
constructor, by [`with`](/spec/declarations/#changing-fields-with), and by a derive template's
[`build`](#display-and-derivation). An invariant is written under the single-line form, under the
variant it governs, or among the variants for the whole type:

```avin
data Span(lo: int, hi: int)
  invariant lo <= hi

data Shape
  Circle(radius: real)
    invariant radius >= 0.0
  Rect(width: real, height: real)
    invariant width >= 0.0 and height >= 0.0, "a rectangle has no negative side"
  invariant self.area() < 1.0e12

impl Shape
  area() -> real = self match
    Circle(r) -> r * r * 3.14159
    Rect(w, h) -> w * h
```

- Under the single-line form the indented block holds only invariants; it declares no variant.
- A variant's invariant reads that variant's fields. One written among the variants holds for every
  variant and reads only `self`.
- A variant with no fields takes no invariant, which would always hold or never. One written for the
  whole type is checked for such a variant too, wherever its name makes a value.
- Matching never makes a value, so a pattern checks nothing.
- The value's fields are evaluated once, in order, and the value made; its variant's invariants are
  checked next, top to bottom, and then the whole type's. The value is given to no other code before
  they hold, but for what a clause passes `self` to. A value inside another is made, and checked,
  first.
- A clause that makes a value of its own type checks that value too, so one that does so every time
  never ends: it runs out of stack.
- The fields are named as parameters are, so a field hides a declaration of the same name. What the
  type's impls add is reached through `self`: `self.area()`.
- A [mirror](/spec/sysl-bindings/) of a Sysl or C type takes no invariant, since its values are made by
  the code it mirrors.

### On classes

A class's invariant holds **whenever no method of the object is running on it**:

```avin
class Account(owner: string, private var balance: long, private var limit: long)
  invariant balance >= -limit, s"$owner is over the limit"

  withdraw(amount: long)
    require amount > 0
    balance -= amount

  lower(by: long)
    limit -= by
```

It is checked:

1. **when construction finishes**, at the end of the most derived class's body, with every
   inherited invariant, so a superclass's invariant may read a field only a subclass's body sets;
2. **when a call of a public method made from outside the object returns**, on every way out,
   after the method's own postconditions;
3. **after an assignment to a field made from outside the object**, `acct.limit = 0` from any code
   of the module.

A call is **from outside** unless its receiver is `self`, written or implicit, in a method or the
body of the same class. So a method may pass through states that break the invariant, and call its
own methods, public ones included, while it does: nothing is checked until the outermost call returns.
A private method is never a boundary: it runs only on behalf of the module, which may be in the middle
of an update.

The boundary is the receiver as written, not the object at run time. A method that calls a public
method of another object, which calls back into the first object through a reference, has made a call
from outside: that call's return checks the invariant, and traps if the first object is part-way
through an update. A callback that sees a half-done update is a bug the trap names.

Calls made while an invariant is being checked are not checked themselves, so an invariant may call
the object's own methods: `invariant items.length <= capacity()`.

```avin
open class Tank(val capacity: int)
  private var level = 0
  invariant 0 <= level <= capacity

  // Passes through a level the tank cannot hold, which only the code inside sees.
  move(taken: int, added: int) -> int
    level += added
    level -= taken
    level

class Heated(capacity: int, var degrees: int): Tank(capacity)
  invariant degrees < 90, s"$degrees degrees is too hot"

fill(tank: Tank) = println(tank.move(0, 60))

main()
  val tank = Heated(100, 20)
  fill(tank)
  println(tank.move(80, 90))
  tank.degrees = 85
  fill(tank)
```

```text
60
70
avin: trap: invariant of Tank failed: `0 <= level <= capacity`; `level` was
            130, `capacity` was 100
  at main.avin:3:13
  after Tank.move at main.avin:14:28
```

- An `object` and a trait take invariants as a class does. A trait's reads the trait's own members, and
  holds of the objects of every class with the trait. Its values must be objects, so a trait with
  invariants is implemented by classes only, and for every instance of a generic class or none.
- An object is held to its superclass's clauses first, then to those of the traits it adds, then to its
  own, each list top to bottom and each clause once. A failure names the type that declares the clause.
- The object's own type decides what is checked, whatever type the call sees it as: `fill` above checks
  the clauses of `Heated`.
- A read of a field is not a boundary, nor is `==`, nor a static member, which has no object. A call the
  core library makes on the object is one, reported at the library's own line. An object that is a
  function is checked where it is called as an object of its class, and not where it is called as a value
  of a function type, which names no method.
- `val s = self` gives the object another name, and a call on `s` is from outside. A lambda, a local
  function or a by-name argument written in a method still calls on `self`.
- A multiple assignment, `(a.low, a.high) = (3, 9)`, is one assignment: each object it writes is checked
  once, after the last store.
- A handle on a Sysl or C type takes no invariant, since its objects are made and changed by the code it
  is a handle on.

### On actors

An actor's invariant is checked when the actor has started and **after every message it handles**,
which is the only way its state changes. A failure is a trap in the actor and is
[supervised](/spec/actors/#supervision) as any trap is:

```avin
import avin.actors.{ActorRef, Restart, spawn}
import avin.time

data CounterMsg
  Increment(by: int)
  Get(replyTo: ActorRef[int])
  Reset

actor Counter(start: int) receives CounterMsg
  var count = start
  invariant count >= 0

  receive
    Increment(by) -> count += by
    Get(replyTo) -> replyTo.tell(count)
    Reset -> count = 0

main()
  val counter = spawn(Counter(1), onFailure = Restart(3, time.minutes(1)))
  counter.tell(Increment(-4))
  println(counter.ask(r -> Get(r), timeout = time.seconds(5)).await())
```

```text
avin: trap in Counter#1: invariant of Counter failed: `count >= 0`; `count`
                         was -3
  at main.avin:11:13
  after Increment
avin: restarting Counter#1
Ok(1)
```

- The clauses stand among the members of the actor's body, and read its fields, its parameters, its own
  methods and `self`, its reference.
- **When it has started** is once its body has run, its first state's `enter` included, and the report
  then says `after starting`. The fresh state a restart makes is checked too, so an actor whose
  start is broken every time runs out of restarts and escalates.
- **After a message** is once its arm is over, whichever way it left it, and before the next message.
  An arm may pass through states that break the invariant and call the actor's methods meanwhile. A
  timer's message, one from an adapter or a watch, and a future's value piped to the actor are messages
  as any is.
- The report names the message by its variant, or by its type where it is no `data` value: ``after a
  message of type `int` ``. For one whose type is a type parameter of the actor's it says `after a message`.
- **What the arm did stands.** A reply it sent has been sent, so an ask it answered has its `Ok`, though
  the actor then fails; one it had not answered times out, as after any trap. An arm that calls `stop()`
  and leaves the state broken fails the actor rather than stopping it.
- A message whose arm traps by itself fails the actor with that trap alone: the state is dropped, and
  nothing is asked of it. The `stopping` block runs unchecked, since it may meet a state a trap left
  half changed.

### On state machines

A state machine's invariants hold **in every state**: they are checked when the machine is made, after
its first state's `enter`, and after every event it handles, once the new state's `enter` has run. An
event an arm answers with `stay` is checked too, since the arm may change the machine's fields:

```avin
data DoorEvent
  Open
  Close

machine Door(limit: int) receives DoorEvent
  var opened = 0
  invariant opened <= limit, s"opened $opened times"
  invariant state() is Closed or opened > 0

  state Closed
    Open -> Opened

  state Opened
    enter
      opened += 1
    Close -> Closed

  receive
    _ -> stay

main()
  val door = Door(1)
  println(door.handle(Open))
  println(door.handle(Close))
  println(door.handle(Open))
```

```text
Opened
Closed
avin: trap: invariant of Door failed: opened 2 times
  at main.avin:7:13
  after Door.handle at main.avin:25:11
```

- A clause stands beside the `state` blocks and holds in all of them; one about some states asks
  `state()`, as the second one above does. Inside a `state` block a clause is an error.
- **Every call of `handle` is checked, one on `self` included**: a method of the machine that handles two
  events passes through a state between them, and the invariants hold there. Otherwise a machine is a
  [class](#on-classes): its other methods and its fields are checked after a call or an assignment from
  outside, its methods may pass through states that break an invariant, and it is held to the clauses of
  the traits it has.
- An [actor's states](/spec/actors/#an-actors-states) are checked as an actor's state is: when it has
  started and after every message.

### Threads and memory

A check runs on the thread that makes the call it follows and takes no lock: the
[memory model](/spec/threads/#the-memory-model) decides what it reads, as it decides what the method
read. An object shared under a `Mutex` has its invariant checked inside the lock when the call is made
inside it, which is where a shared object's calls belong. A value `old` keeps is reachable until the
call returns, so the collector keeps it, and a clause allocates only what its own expression does.

## Type attributes

A **discrete** type is one whose values can be counted from the first to the last: an enumeration,
and a ranged type over an integer type or `char`, or over a distinct type of one, with at most 2^31
values. Every
discrete type conforms to the prelude trait `Discrete`:

```avin
trait Discrete
  static first() -> Self
  static last() -> Self
  static values() -> Seq[Self]
  ordinal() -> int
  successor() -> Option[Self]
  predecessor() -> Option[Self]
  name() -> string
  static valueOf(name: string) -> Option[Self]
```

- **`T.first`** and **`T.last`** are the least and greatest values: an enumeration's first and last
  variant, a ranged type's `lo` and `hi` (the last below `hi` for `..<`).
- **`T.values`** is every value from `T.first` to `T.last`, in order, as a sequence typed `T`, so
  `for p in Percent.values` loops over the range with no check in the loop.
- **`x.ordinal`** is the position from 0: a variant's place in its declaration, a ranged value's
  distance from `T.first`.
- **`x.successor()`** and **`x.predecessor()`** are the next and previous values, `None` past either
  end, since a loop meets the end as a matter of course.
- **`x.name`** is an enumeration variant's name as declared, and a ranged value's decimal text, or for
  `char` the character itself. **`T.valueOf(text)`** reads it back, answering `None` for text that
  names no value, a number outside the range included; it never traps.

`Enumerable`, which an enumeration [derives](/spec/derivation/#enumerations), extends `Discrete`; its
`values` stays a `Vector[Self]`, a `Seq[Self]` that narrows the result, and its derive
template gives `first`, `last`, `successor` and `predecessor` beside what it gave before. A ranged
type conforms to `Discrete` without a `derives` clause, since everything it answers follows from its
interval; its `values` is computed by index and holds no element in memory.

```avin
type Weekday = int within 1..7

data Suit derives Enumerable
  Clubs
  Diamonds
  Hearts
  Spades

main()
  for d in Weekday.values
    print(s"${d.ordinal}:$d ") // 0:1 1:2 2:3 3:4 4:5 5:6 6:7
  println()
  println(Suit.first) // Clubs
  println(Hearts.successor()) // Some(Spades)
  println(Spades.successor()) // None
  println(Weekday.valueOf("8")) // None
  println(Weekday.last.predecessor()) // Some(6)
```

A `real` ranged type, or an integer one of more than 2^31 values, has `first` and `last` and is not
discrete; the `last` of a `real` one written with `..<` is the greatest `real` below `hi`. A predicate type has no attributes:
what it admits is known only by testing.

## A violation

Every broken contract is a trap, reported in the [form every trap takes](/spec/errors/#a-traps-report):
the reason, then each place on a line of its own. A clause that gives no message reports its
condition as written, in backquotes:

```text
avin: trap: requirement failed: `n >= 0`; `n` was -3
  at main.avin:2:11
  called at main.avin:9:3
```

| Broken | Reason | Places |
|---|---|---|
| A precondition | ``requirement failed: `n >= 0`; `n` was -3`` | `at main.avin:2:11`, `called at main.avin:9:3` |
| …with a message | `requirement failed: half of a negative number, -3` | `at main.avin:2:11`, `called at main.avin:9:3` |
| A postcondition | ``guarantee failed: `result * 2 <= n`; `result * 2` was 8, `n` was 7`` | `at main.avin:3:10`, `returning at main.avin:5:3` |
| An invariant | `invariant of Account failed: ada is over the limit` | `at bank.avin:2:13`, `after Account.lower at main.avin:14:3` |
| …of an actor | ``invariant of Counter failed: `count >= 0`; `count` was -3`` | `at main.avin:11:13`, `after Increment` |
| …of a data type | ``invariant of Span failed: `lo <= hi`; `lo` was 3, `hi` was 2`` | `at main.avin:2:13`, `made at main.avin:9:3` |
| A range | `110 is out of range for Percent (0..100)` | `at main.avin:3:45` |
| A predicate | `7 is not an Even (self rem 2 == 0)` | `at main.avin:6:12` |

- **A comparison shows the values it compared.** Where a clause with no message is a comparison, its
  failure says what each operand was, as `assertEq` does: the operands that are numbers, `char`s or
  `bool`s, but for literals, whose values are already in the condition. Each operand is evaluated
  once, for the check, and the failure shows that value. A chain such as `low <= x < high` stops at
  the first link that fails, and shows the operands evaluated up to there. A condition joined by
  `and` or `or` shows only its text, and an operand whose type is a type parameter is not shown.
- **The first place is the clause; the second is where it was broken.** A precondition's second place
  is the call that broke it, since the caller owes it; a postcondition's is the return taken, so an
  early `return` is told from falling off the end; an invariant's is the call or assignment that left
  the object, with the method's name, or for a data value the place it was made.
- A precondition of a core library function reports the program's call, as every trap in the library
  [does](/spec/errors/).
- A range or predicate trap shows the value when it is a number, a `char` or a `bool`, and says
  `the value` otherwise. No contract's trap prints a string or a structure of its own accord, since
  it may be large or private; a message shows one by interpolating it.
- A trap runs no deferred statement and no postcondition, and is never a `Result`; it reaches the
  thread's or actor's supervision as every trap does. A test expects one with
  `@test(should_trap: "requirement failed")`.

### A trap in a clause

A clause may trap before it has an answer: an index out of range in its condition, or a division by
zero in its message. That is not the clause failing, so the reason is the trap's own, and the report says
that a clause was being checked, which one, and its second place, as a failure of the clause would:

```avin
ratio(n: int, k: int) -> int
  require n div k > 0
  n

main() = println(ratio(1, 0))
```

```text
avin: trap: division by zero
  at main.avin:2:11
  checking `require n div k > 0`
  called at main.avin:5:18
```

An `ensure` clause shows `returning at` and the way out that was taken, and an `invariant` what left the
value it was checking: `made at`, `after Account.withdraw at` or `after assigning Account.limit at`. The
clause is on one line, and cut where it is wider than the page. Only the clause's own code says so, calls of the standard library
included: a trap inside a function of the program that the clause calls, or in a lambda it passes, is
reported at its own place, as it is anywhere else. So is one in what `old(…)` holds.

## Display and derivation

- A ranged or predicate value displays as its base, and so does a distinct one: a `Percent` prints
  `40`, a `Meters` `4200`, and a format specifier applies to it as to its base (`f"${run}%.2f"` is
  `4200.00`). A derived `Display` or `Debug` of a data type shows such a field as its
  base would.
- A ranged or predicate type's description, a field's `fieldType` or [`typeOf[Percent]()`](/spec/derivation/#what-a-ranged-type-admits),
  says what it narrows: its base, its interval and whether it has a `where`.
- A derive template's walk sees a field's declared type: a `FieldType` names `Percent`, and a template
  bounded by a trait reaches the field through its base's impl. `T.walkShape`, which has no value to
  pass, gives its hook the declared type where that meets the hook's bound, and the root where it does
  not: a trait with a member answering `Self` in a `Result` has no impl for `Percent`, and the field is
  described as the `int` it is built from.
- **`T.build(b)` checks what it makes.** A field of a ranged or predicate type is read through the
  builder's `field` or `missing` hook at its root, and admitted as it is supplied; a distinct type
  admits every value of its base. A builder's input comes from outside, so a failure is never a trap:
  it is reported through the builder's hook `invalid(f: FieldShape, reason: string) -> E`, with the
  reason the trap would have given, and `build` answers `Err`. A TOML table with `percent = 140`
  decodes to an error naming the field, and so does the same value in MessagePack, CBOR or a SQLite
  row: each of the core library's decoders has the hook. A builder with no `invalid` cannot build a
  type with such a field, an error at the `derives` entry naming the field. A data type's invariants,
  once the value is made, are reported through `invalid(v: VariantShape, reason: string) -> E`, with the
  first one broken as the reason. A builder without that hook cannot build a type with invariants, an
  error at the `derives` entry.
- **A class's object is built the same way.** Its constructor runs, its body included, and then every
  clause the object is held to is asked, its superclass's and its traits' among them, in the order a
  check has. What the program's own code makes on the way, in the class's body or for a default, is
  checked as anywhere, and traps.

## Bindings

A [Sysl binding](/spec/sysl-bindings/) takes a contract as any bodiless declaration does, and its
clauses are checked around the call into Sysl: the preconditions before it, the postconditions after
the result has crossed back:

```avin run
@sysl("sysl.text.repeat")
repeat(s: string, times: int) -> string
  require times >= 0
  ensure result.byteLength == s.byteLength * times

main()
  println(repeat("ab", 3))
  println(repeat("é", 2))
```

```text output
ababab
éé
```

`repeat("ab", -1)` stops the program at the clause, at that call, before anything crosses into Sysl.

A parameter of a ranged, predicate or distinct type crosses as its base, already admitted, and may
be one inside a collection or a callback's result. A result of a ranged or predicate type is checked
as it crosses back, and traps where the binding was called, as an out-of-range integer result does. It
comes back only as the whole result: inside an `Option`, a `Vector` or a tuple, as a callback's
parameter, or as a mirror's field it is refused, since a value inside another is not narrowed; bind
the root and admit the value. The same holds of a [C binding](/spec/c-bindings/), where an `Array` of
ranged or predicate values goes to C only through a `const` pointer, since what C writes through any
other would come back unchecked.

## The core library

The core library states as contracts what it already promises, and promises nothing new by them:

- **A `require` is written where a function already traps on a bad argument**: an index outside a
  collection, a negative count or size, a slice whose ends are out of order, a divisor of zero in a
  library function. The trap was already the caller's bug; the clause names it, reports it at the
  caller as a requirement failed, and shows it in the documentation.
- **A failure a correct program can meet stays a `Result` or an `Option`**, never a clause: parsing,
  reading, looking a key up, decoding.
- **An `ensure` is written only where it is cheap and is what callers rely on**, such as the length of
  a result that the function's documentation already states; none walks a collection to check itself.
- **No signature changes to a ranged or distinct type** for this: a parameter that is an `int` stays an
  `int`, with a `require`, so no program's source stops compiling.

## In the documentation

A contract is part of a declaration's meaning, so [`avin doc`](/getting-started/#api-documentation) and
an editor's hover show it as written: a function's `require` and `ensure` clauses under its header,
each with its message; a ranged or predicate type's `within` and `where`; a distinct type's base; and
the invariants of a data type, class or actor. A private helper a clause calls is named but not
documented, as anything private is not.

## Cost

A contract costs what it says, where it says it, and nothing elsewhere:

| Form | Cost |
|---|---|
| `require` | the condition and one branch, per clause, on entry |
| `ensure` | the condition and one branch, per clause, on every way out |
| `old(e)` | evaluating `e` on entry, and a slot that holds it until the return |
| A class invariant | a call of the type's check after each call from outside, and after each assignment from outside |
| A data invariant | a call of the check each time a value is made |
| An actor invariant | a call of the check when the actor has started and after each message, and finding which message it was |
| A machine invariant | as a class invariant, and a call after each `handle` on `self` |
| `within` | one or two comparisons where a value enters the type: a binding, an argument, a return, a field, a conversion, a value crossing back from a binding; one where a bound is the base's own limit; none in arithmetic, which is the root's |
| `where` | a call of the predicate at the same places |
| A ranged, predicate or distinct value at rest | nothing: it is laid out as its base, in a field, a collection or a register |

**No check is ever removed silently.** The compiler leaves a check out only where it has shown that
the check cannot fail: a literal in range, `p + 0` stored back in a `Percent`, a value of `T.values` in a loop, a `Percent` passed
to a `Percent` parameter, a precondition implied by a test the caller just made. Removing such a check
changes nothing a program can observe. There is no switch that turns checking off: a program means
the same in every build, at `-O0` and `-O2`, in a test and in a release.

## Checking and proving

The clauses of this chapter are also **what a proof proves**. Proving a program shows, before it
runs, that a clause holds on every run, and it reads the same clauses with the same meaning, so
nothing on this page changes when a program starts being proved:

- a `require` is what each call must establish, and what the function's body may assume;
- an `ensure` is what the body must establish on every way out, and what a caller may assume after
  the call;
- an invariant is what each constructor and each boundary call must re-establish, and what each call must
  establish of the objects it gives, which the function may then assume of them;
- a `within` or `where` is what each entry into the type must establish (a binding, an argument, a
  return, a field, a conversion, a binding's result) and what every reader of the type may assume,
  so a proof sees that `p * 2` of a `Percent` below 50 can be stored back in a `Percent`;
- the coverage of a `match` on a ranged type is already decided by the checker, and a proof uses it.

A check a proof has discharged cannot fail, so the optimizer may leave it out, as it leaves out any
check it has shown cannot fail. A clause is a proof's material only if its meaning is its value:
that is why a [contract expression](#what-a-contract-may-say) neither assigns nor loops nor waits, and
why a call it makes should change nothing. The forms a proof adds, quantifiers in a clause, loop
invariants and variants, a recursive function's variant, functions declared pure, what a call may read
and write, and values that exist only for the proof, extend this chapter without changing it; they
are [verification](/spec/verification/)'s.

## Diagnostics

| Mistake | Diagnostic |
|---|---|
| A clause after a statement | `` a `require` clause stands at the head of the body, before any statement; to check a condition here, call `assert(…)` `` |
| `require(…)` at the head of a body | `` a precondition is the clause `require n > 0`, written without parentheses; `avin fmt` rewrites the call to it `` |
| A call of `require` anywhere else | `` `require` is a precondition, the clause `require condition` at the head of a function's body; to check a condition at this point, call `assert(…)` `` |
| `require` in a class body | `` a class body takes no `require` clause; to check a condition as an object is made, call `assert(…)` `` |
| `ensure` with no body to return from, in a class body | `` a class body takes no `ensure`: write an `invariant` for what construction guarantees `` |
| `result` outside an `ensure` | `` `result` names the returned value only in an `ensure` clause `` |
| A parameter named `result` beside an `ensure` | `` the parameter `result` would be hidden by the `ensure` clauses of `f`; rename it `` |
| `old` holding `result` or `old` | `` `old(…)` is evaluated on entry, before `result` exists `` |
| `old` of a mutable value | warning: `` `old(items)` keeps the same Buffer, not its contents; keep a value instead, such as `old(items.length)` or `old(items.toVector)` `` |
| A statement in a contract expression | `` a contract states a fact and changes nothing: an assignment cannot stand in a `require` clause `` (and so on for each form refused) |
| A condition that is not a `bool` | `` expected `bool` for the condition of this `ensure` clause, found `int` `` |
| A precondition on an override | `` an override takes the preconditions of the member it overrides, `Shape.scale`, and declares none `` |
| Preconditions from two declarations | `` `push` takes preconditions from both `Stack` and `Queue`; a member takes them from one declaration at most `` |
| `@tailrec` beside `ensure` | `` `sumTo` cannot be `@tailrec`: its `ensure` clause on line 3 is checked after each call returns; move the loop into a local function `` |
| A literal out of range | `` `140` is not a Percent (0..100) `` |
| A collection of the base where one of the narrower type is expected | `` expected `Vector[Percent]`, found `Vector[int]`: a collection is not narrowed; write `v.map(n -> Percent(n))` `` |
| An empty interval | `` `within 10..1` admits no value `` |
| An interval outside its base's | `` `Teen` must lie within Percent (0..100), and `within 13..190` does not `` |
| A bound that is not a constant | `` a bound of `within` is a constant of `int`: a literal, its negation or arithmetic, or `int.MinValue` and `int.MaxValue` `` |
| `within` on a base with no order of its own | `` `within` narrows an integer type, `char`, `real` or a distinct type of one; narrow a `string` with `where` `` |
| A pattern outside the interval | `` this pattern never matches: `150` is not a Grade (0..100) `` |
| A missing case | the usual message, naming an admitted value: `` this `match` does not cover every `Grade` value, such as `51` `` |
| A trait impl for a ranged or predicate type | `` `Percent` is an `int` and has `int`'s traits; a type with traits of its own is a `distinct type` `` |
| A distinct type mixed with its base | `` `+` needs two Meters, not Meters and real; write `Meters(x)`, or `m.repr` for the real `` |
| Two values of a distinct type multiplied | `` `*` of two Meters would not be a Meters; scale by a real (`m * 2.0`), or declare the product's type with an operator method `*` on Meters `` |
| A distinct type divided into its base | `` `real / Meters` is no Meters; write `k / m.repr` for the real `` |
| An operator method a distinct type already has | `` Meters already divides by Meters and by real; an operator method `/` takes another type `` |
| An operator method on a ranged or predicate type | `` `Percent`'s operators are int's; an operator method belongs on a `distinct type` `` |
| `within` or `where` on a distinct type | `` a distinct type narrows through a ranged type over it: `distinct type Celsius = real` and `type BodyTemp = Celsius within 30.0..45.0` `` |
| An invariant on a variant with no fields | `` `Empty` has no fields, so an invariant on it says nothing `` |
| An invariant on a mirror | `` a mirror's values are made by the code it mirrors, which checks no invariant of Avin's; check the condition with `require` in the functions that take one `` |
| A derived `build` of a type with invariants, by a builder that cannot report one | `` `Span` cannot derive `Decode`: it has invariants, which `build` checks, and the builder `Reader` declares no method `invalid(v: VariantShape, reason: string) -> E` to report a value that breaks one `` |
| An invariant on a handle | `` a handle's objects are made by the code it is a handle on, which checks no invariant of Avin's; check the condition with `require` in the methods that rely on it `` |
| An invariant in a `state` block | `` an invariant holds in every state, so it stands beside the `state` blocks; … `` |
| An invariant in an impl | `` an impl declares no invariant: it stands in the body of the type itself, whose values it is true of `` |
| A trait with invariants implemented for a type that is no class | `` `Sized` has invariants, which only the objects of a class are held to; `Point` cannot conform to it `` |
| …or for some instances of a class | `` `Sized` has invariants, which every object of a class is held to, so an impl of it has no bounds of its own `` |
| A lambda with a contract | `` a lambda takes no contract: declare a local function and pass it `` |
