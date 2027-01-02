---
title: Verification
summary: Contracts proved rather than checked — `for all` and `for some`, `implies`, loop and recursion variants, ghost clauses and ghost values, pure functions, what a call may write, `avin prove` discharging every condition through Why3 with integer overflow among them, and the checks a proof removes.
weight: 17
---

A [contract](/spec/contracts/) is checked on every run that reaches it. **A proof shows, before the
program runs, that it holds on every run there could be.** Both read the same clauses with the same
meaning, so a program does not change when it starts being proved: what changes is that some of its
checks are shown never to fail, and the compiler leaves them out.

This chapter adds what a proof needs that checking did not: quantifiers that say something of every
element at once, clauses on loops and recursive functions that let a prover follow them, functions
declared pure so a clause may call them, what a call may change, and values that exist only for the
proof. `avin prove` turns the program's conditions into goals for the Why3 platform and its provers
and reports, at each clause and each operation, what was proved and what was not.

```avin
pure isSorted(xs: Vector[int]) -> bool =
  for all i in 0..<xs.length, j in i..<xs.length: xs(i) <= xs(j)

binarySearch(xs: Vector[int], key: int) -> int
  ghost require isSorted(xs)
  ensure 0 <= result <= xs.length
  ensure for all i in 0..<result: xs(i) < key
  ensure for all i in result..<xs.length: key <= xs(i)
  var lo = 0
  var hi = xs.length
  while lo < hi
    invariant 0 <= lo <= hi <= xs.length
    invariant for all i in 0..<lo: xs(i) < key
    invariant for all i in hi..<xs.length: key <= xs(i)
    variant hi - lo
    val mid = lo + (hi - lo) / 2
    if xs(mid) < key then lo = mid + 1 else hi = mid
  lo
```

`avin prove` shows that every index is in range, that no arithmetic overflows, that the loop stops,
and that the result is where `key` belongs: before it every element is smaller, from it on none is.
Written `val mid = (lo + hi) / 2`, the same function does not prove:

```text
search.avin:15:16: cannot prove that `lo + hi` stays within int
  for example: lo = 1073741824, hi = 1073741825, xs.length = 1073741825
  (CVC5 and Z3: unknown in 5 s; Z3 gave the example)
```

A run with an array that long traps there, as every overflow in Avin does; the proof finds it with no
such array and no test that builds one.

[Quantifiers](#quantifiers) and [`implies`](#implies) run today, in a contract and anywhere else. A
loop's [`invariant` and `variant`](#loops) and a [recursive function's `variant`](#recursion) are
checked when the program runs, as every contract is. `avin prove` proves
[functions over integers, `bool`, tuples, data types and `Vector`](#what-avin-prove-covers), with their
loops and variants. [Ghost clauses](#ghost-clauses) are read and checked and never run, and
`avin prove` reports a declaration that has or relies on one as not supported.
[Pure functions](#pure-functions) are declared and checked, the core library's own queries among them,
and a proof uses what they mean. [`writes` clauses](#what-a-call-may-change) are checked against the
body; `reads` is not read yet. The other forms on this page are the design of what the compiler will
accept, and do not run until it does.

## One meaning, checked or proved

Every clause of [contracts](/spec/contracts/#checking-and-proving) is a proof's material as it
stands: a `require` is what each call must establish and what the body may assume; an `ensure` what
the body must establish on every way out and what a caller may assume after the call; an invariant
what each constructor and boundary call must re-establish and what every method may assume on entry;
a `within` or `where` what each entry into the type must establish and what every reader may assume.
The forms below add to that list and change nothing on it.

Proving is **of the contract**. A proof that `sort` returns a vector whose elements are each
`>= 0` says exactly that, and nothing about whether they are in order; a wrong contract is proved as
easily as a right one, and the contract is the part a reader must still read.

## Quantifiers

A clause may say something of every element of a range or a collection, or of at least one:

```avin
for all i in 0..<xs.length: xs(i) >= 0
for some k in keys: k.startsWith("x-")
for all i in 0..<n, j in i..<n: xs(i) <= xs(j)
```

- **`for all binders: condition`** is true when `condition` holds for every value the binders take;
  over an empty domain it is true.
- **`for some binders: condition`** is true when `condition` holds for at least one; over an empty
  domain it is false.
- A **binder** is `name in domain`. Several binders are separated by commas, and a later domain may
  name an earlier binder (`j in i..<n`). A pattern binds as in a `for` loop:
  `for all (k, v) in pairs: v > 0`.
- The **condition** is a `bool` contract expression, and it extends as far as the expression can, to
  the end of the clause or to the closing bracket around the quantifier, as a lambda's body does.
  Parentheses end it sooner: `(for all x in xs: x > 0) and ok`. A clause's message still follows its
  comma: `ensure for all x in result: x >= 0, "a negative element"`.
- The domain ends at the first `:` at its own level, so a type ascription in a domain is
  parenthesized.

`all` and `some` are keywords only directly after `for` and before a binder, so a loop over a
collection named `all` (`for all in groups`) and a local named `some` keep their meaning: two names
before `in` make a quantifier, one makes a loop.

A condition may also stand on a line of its own, indented under the `:`.

A quantifier is an expression, legal wherever a `bool` is; outside a contract it reads naturally as a
test (`val ordered = for all i in 1..<n: xs(i - 1) <= xs(i)`).

```avin run
// Where `key` belongs in `xs`.
search(xs: Vector[int], key: int) -> int
  require for all i in 1..<xs.length: xs(i - 1) <= xs(i), "not in order"
  ensure for all i in 0..<result: xs(i) < key
  ensure for all i in 0..<xs.length: xs(i) == key implies i >= result
  var i = 0
  while i < xs.length and xs(i) < key do i++
  i

main()
  val xs = [1, 3, 5, 7]
  println(search(xs, 4))
  println(for some i in 0..<xs.length, j in i + 1..<xs.length: xs(i) + xs(j) == 10)
  println(for all (name, age) in [("Ada", 36), ("Alan", 41)]: age > 36)
```

```text output
2
true
false
```

`old` in such a clause is evaluated on entry, before the quantifier's variables have values, so its
operand names none of them: `old(xs.toVector)(k)` rather than `old(xs(k))`.

### Domains

| Domain | Values | When the program runs |
|---|---|---|
| a `Range` (`0..<n`, `a..b`, `0..<n by 2`) | the range's integers | evaluated as a loop over the range, stopping at the first value that decides it |
| a collection (any `Iterable`) | its elements, in order | evaluated as `forall` and `exists` are |
| `T.values` of a `Discrete` type | every value of `T` | evaluated as a loop over them |
| a type: `x in int`, `p in Percent`, `s in string` | every value of the type | never: the clause must be [ghost](#ghost-clauses) |

A quantifier over a type says something no run could check (`for all n in int: n * 0 == 0`), so it
stands only where nothing evaluates it: a ghost clause, a ghost value, a ghost function.

### `implies`

`a implies b` is true unless `a` is true and `b` false, and evaluates `b` only when `a` is true. It
binds more loosely than `or` and groups to the right, so `a and b implies c or d` is
`(a and b) implies (c or d)` and `a implies b implies c` is `a implies (b implies c)`. It is the
conditional a quantified clause most often needs:

```avin
ensure for all i in 0..<xs.length: xs(i) == key implies i >= result
```

`implies` is a word operator beside `and`, `or` and `not`, and as they are, a keyword everywhere.

## Ghost clauses

A clause written **`ghost require`**, **`ghost ensure`** or **`ghost invariant`** is proved and never
checked. It is how a contract says what no run should pay for, or what no run could evaluate:

- a fact too costly to check on every call: `isSorted` above compares every pair of elements, so
  checking it would make a search that costs `log n` cost `n²`;
- a fact over a type (`for all n in int: …`);
- a fact that reads a [ghost value](#ghost-values).

A clause that reads a ghost value or quantifies over a type and is not written `ghost` is an error
that names the clause to write: no check is ever removed silently, and a clause that cannot be
checked says so where it is written.

```avin run
// Doubling a whole number of halves gives it back.
halved(n: int) -> int
  require n >= 0
  ghost ensure n mod 2 == 0 implies result * 2 == n
  ghost ensure for all k in int: k * 2 == n implies result == k
  n div 2

main() = println(halved(8))
```

```text output
4
```

The word goes with a clause wherever one stands: at the head of a function's body, on a method with no
body, and in a class, a trait, an actor, a data type and a variant. An override takes a ghost clause as
it takes any other. `ghost` is a name everywhere else.

**A ghost clause is a promise only a proof keeps.** In a program that has not been proved, nothing
checks it: a caller that passes an unsorted vector to `binarySearch` gets a wrong index, not a trap.
`avin prove` reports every ghost clause it could not prove as a failure like any other, and `avin doc`
and an editor's hover show the word `ghost` with the clause.

## Loops

A loop's clauses stand at the **head of its body**, before its first statement, as a function's do:

```avin run
isqrt(n: int) -> int
  require n >= 0
  ensure long(result) * long(result) <= long(n) < long(result + 1) * long(result + 1)
  var r = 0
  while long(r + 1) * long(r + 1) <= long(n)
    invariant 0 <= r <= 46340
    invariant r * r <= n
    variant n - r * r
    r += 1
  r

main()
  println(isqrt(50))
  println(isqrt(2147483647))
```

```text output
7
46340
```

- **`invariant condition`** (and `invariant condition, message`) holds before the loop's first test
  and after every pass. With the loop's test false, it is what the code after the loop knows.
- **`variant measure`** names a quantity that is never negative at the head of a pass and is smaller
  at the head of every pass than at the one before, so the loop cannot run for ever. The measure is an
  integer expression, or a tuple of them compared left to right (`variant (rows - r, cols - c)`), each
  part never negative. A variant takes no message: its failure says which way it failed.
- `ghost invariant` is a loop invariant that is proved and not checked.
- `old(e)` in a loop's clause is `e`'s value on entry to the function, as everywhere; a value from
  the loop's entry is a `val` (or a ghost `val`) bound before the loop. The function is the one
  declared around the loop, a local function among them; a lambda takes no contract, so a loop in one
  reads the values of the function the lambda is written in. `e` may name nothing the function's body
  declares, which has no value on entry, and a loop in no function, in a class body or a module-level
  value, has no `old`.
- A clause is a [contract expression](/spec/contracts/#what-a-contract-may-say): it states a fact and
  changes nothing.

The clauses go on every loop: `while`, `loop`, the body of a `do … while`, and `for`. Those of a `for`
with several generators belong to the innermost loop, as a `break` in its body does, and are checked
at each of its tests, whatever its guards leave out.

`invariant` and `variant` are keywords only where they begin a clause at the head of a block, followed
by a space and the condition or the measure. Everywhere else they are ordinary names: `variant(x)` is a
call, `variant += 1` an assignment, and `variant append 3`, a name and one argument after the word, an
infix call.

### `for` loops

A `for` over a range or a finite collection stops when its domain is exhausted, so it takes no
variant. Its invariant may name the loop variable only when the loop runs over a range: there the
invariant holds at the head of each pass with the variable bound to the pass's value, and after the
last pass with the variable read as the range's end. Over a collection no element is current between
passes, so an invariant that needs a position loops over `xs.indices`:

```avin run
sum(xs: Vector[int]) -> long
  ensure result == xs.map(x -> long(x)).sum
  var total: long = 0
  for i in 0..<xs.length
    invariant total == xs.take(i).map(x -> long(x)).sum
    total += long(xs(i))
  total

main()
  println(sum([3, 4, 5]))
```

```text output
12
```

The range's end is the value after its last: of `a..<b` that is `b`, and of `a..b` it is `b + 1`. Where
`b` is the largest value of its type there is no such value, and an invariant naming the variable traps
after the last pass: ``after the last pass `i` reads one past the end of its range, which no `int`
is``. A range with a step reads its limit, and one that includes its limit the value one past it in
the step's direction: after `for i in 0..10 by 4`, whose last pass has 8, `i` reads 11.

A range that starts past its end, `5..<3`, has no value to give the variable, so the invariants that
name it are not checked; the others are. One that is empty because it ends where it starts, `5..<5`,
reads its end.

### When they run

1. Before each test of the loop's condition, the first and the last included, the invariants are
   checked, top to bottom.
2. When the test passes, the variant is evaluated and checked: never negative, and smaller than its
   value at the previous pass's head.
3. The body runs. `continue` goes back to step 1.

A `break` and a `return` leave without checking the invariants, since the code after a `break` knows
what held where the `break` was. A `loop` and a `do … while` check their invariants at the head of
each pass and where the `do … while` tests its condition: once before the first pass and once for each
test.

A failed clause stops the program as [every contract](/spec/contracts/#a-violation) does, with its
message, or its text and the values it compared, at the clause:

```text
avin: trap: loop invariant failed: `r * r <= n`; `r * r` was 9, `n` was 8
  at isqrt.avin:7:15
```

A variant says what its measure was and is. In the core library, which the program calls, the trap is
reported at the program's call, as its other traps are.

## Recursion

A recursive function says why it stops with a **`variant` clause** beside its `require` and `ensure`.
At every call that can come back to the function, the callee's variant over the arguments of that
call must be never negative and smaller than the caller's. Ackermann's function decreases a pair:

```avin run
gcd(a: int, b: int) -> int
  require a >= 0 and b >= 0
  ensure result >= 0
  variant b
gcd(a, 0) = a
gcd(a, b) = gcd(b, a mod b)

ackermann(m: long, n: long) -> long
  require m >= 0 and n >= 0
  variant (m, n)
ackermann(0, n) = n + 1
ackermann(m, 0) = ackermann(m - 1, 1)
ackermann(m, n) = ackermann(m - 1, ackermann(m, n - 1))

@tailrec
countdown(n: long) -> string
  variant n
  if n == 0 then "done" else countdown(n - 1)

main()
  println(gcd(1071, 462))
  println(ackermann(2, 3))
  println(countdown(1000000))
```

```text output
21
9
done
```

In `gcd` the next `b` is `a mod b`, which is below `b`. The variant is checked before the call, on the
arguments, so nothing is left to do after the call and a function with a variant still loops its self
calls in [tail position](/spec/contracts/#tail-calls): `@tailrec` and `variant` stand together.

A call is made in this order: its arguments are evaluated, each once; the callee's variant is measured
over them and compared; then the call is made, and the callee checks its preconditions. The caller's
variant is measured as the caller is entered, after its preconditions, so it is the value from before
anything the body changes.

**Functions that call one another in a cycle** each declare a variant of the same shape (one integer
each, or tuples of one length), and every call around the cycle must decrease it. Where one function
of such a cycle declares a variant and another does not, the other is an error. A constructor and the
default of a parameter can declare none, so a call one of them makes is not checked.

**A call made in a lambda** or a by-name argument is the function's it is written in. A function with a
variant is not passed by its name as a value to code that could come back to it, since a call of a
value checks nothing: `kids.map(k -> weight(k, fuel - 1))` is checked.

**A method's variant belongs to the member**, as its preconditions do: an override takes the variant of
the member it overrides and declares none. A call that chooses its method when the program runs may
run the member it names or any override of it, and it is checked where any of them can come back. What
it is checked against is the variant the member declares; an override whose member declares none may
have its own, and then a call through the member is an error.

A call in a function's own `require` or `variant` clause is not checked; one in an `ensure` clause is.

## Termination

A proof that a function **returns** needs a variant on each of its loops but a `for`, and on its
recursion. Without one, `avin prove` still proves everything else about the function: what holds if
and when it returns, and that it never traps on the way. It lists the loops and the recursion with no
variant as "termination not proved", which is a note, not a failure: a server's accept loop, an
actor's turn loop and a search for a counterexample to the Collatz conjecture are correct programs
that no one can show to stop.

A **pure** function and a **ghost** function must stop, since a clause that calls one must have a
value: each of their loops and recursions has a variant or is an error.

## Pure functions

A function declared **`pure`** depends only on its arguments and on what it reads, changes nothing,
and stops. A clause may call it, and a proof reads its definition:

```avin run
pure count(xs: Vector[int], x: int) -> int =
  xs.filter(y -> y == x).length

pure isPermutation(a: Vector[int], b: Vector[int]) -> bool =
  a.length == b.length and for all x in a: count(a, x) == count(b, x)

largestFirst(xs: Vector[int]) -> Vector[int]
  ensure isPermutation(xs, result)
  xs.sortBy(x -> -x)

main()
  println(largestFirst([2, 5, 2]))
  println(isPermutation([2, 5, 2], [5, 2, 5]))
```

```text output
[5, 2, 2]
false
```

`pure` is written before the declaration's name, on a function, a method, a `def` member or a local
function. A pure function:

- writes nothing outside its own locals: no field, no element of a collection it did not make, no
  module `var`;
- makes no call of a function that is not pure, so it does no input or output, starts no thread,
  sends no message and blocks on nothing;
- may declare and assign its own `var`s, loop with a variant, allocate and return new values, and
  trap where its preconditions or its operations say it does;
- stops: every loop but a `for` and every recursion has a variant.

```avin run
class Tally(private var n: int)
  add(k: int) = n += k
  pure def value -> int = n

pure total(xs: Vector[int]) -> int
  val t = Tally(0)
  for x in xs do t.add(x)
  t.value

pure applied(f: (int) -> int, n: int) -> int = f(n) + 1

main()
  println(total([1, 2, 3]))
  println(applied(n -> n * n, 3))
```

```text output
6
10
```

`Tally.add` is not pure, and `total` may call it: **an object a pure function made is its own**, and a
method that writes only its receiver may be called on it. What the object holds is not made so: an
element read back out of a `Buffer` is whatever was put in. Where the compiler cannot tell that an
object is the function's own, it is not. What a function writes is worked out from its body, so a
constructor and a parameter's default, which no declaration calls pure, are judged by what they do.

A lambda's parameter, or that of a local function used as a value, may be any object, so nothing is
assigned through it. A function value given to a pure function is taken as pure, so it assigns no
variable outside itself and changes no object made outside it, the function's own among them.

A `for` over a range, an array or a collection of the core library is pure, while it adds nothing to the
collection it walks. An iterator of any other kind may have no end, so a pure function does not walk one.
The same holds for a trait of the core library, such as `Seq` or `Map`, once the program has a type of
its own that is one. A binding, an intrinsic and an abstract member
have no body to check: declared pure, a binding's word is trusted as the rest of its contract is, and
an abstract member holds every override.

**What a pure function calls must stop as well.** A constructor, a default, or a method called on an
object the function made has a variant on each of its loops and recursions, or the call is an error; the
core library's own loops are trusted. A call comes back to its function through a method chosen when the
program runs, through a method of a type argument (`sizeOf(node)` calls `Node.size`), and through a
comparison of a type with its own `equals`. Each function around such a cycle needs a variant, and one
with no variant to declare, a constructor or a library function, cannot be part of it. A function named
as a value where it can come back to itself, `twice(f, n)` in `f`, is an error, since a call of a value
is measured by nothing, and so is a call that comes back from the function's own `require` or `variant`.

The ghost clauses of a pure function call only pure functions, although nothing runs them, since a proof
reads them. The `invariant` of a class whose objects it makes or uses is held to the same.

A generic pure function that compares, hashes or renders a value of a type parameter is pure at the
types whose own `equals`, `hash` or `display` is; a `display` is, for this, when it writes its writer
alone.

A pure function taking a function value is pure at a call where the argument is pure: a lambda whose
body is a contract expression calling pure functions, or a pure function named. `count` above is pure
because `filter` is pure in its function argument and `y -> y == x` is pure.

**A clause that calls a function not declared pure is still checked**, as it always was, but a proof
does not rest on it: `avin prove` reports that clause as not provable and names the call.

**The core library declares its pure members**, and its documentation shows the word. They are the
queries of `Vector`, `List`, `ArraySeq` and ranges (`length`, indexing, `take`, `slice`, `contains`,
`forall`, `exists`, `map`, `filter`, `sum`, `sorted` and the rest), those of `Option` and `Result`, the
methods of strings, characters and numbers, and what `HashMap`, `TreeMap`, `OrderedMap` and the sets beside
them answer or make. A `Buffer` or an `Array` is read by pure members too: `length`, indexing, `contains`,
`forall`. So a clause such as `xs.take(result).forall(x -> x < key)` is one a proof can rest on.

Some members are not declared pure, and a pure function does not call them:

- those of a trait a program may implement, `Seq`, `Map`, `Set`, `Iterable` and `Iterator`, since a
  program's own may do anything: a pure function takes a `Vector[int]` or a `HashMap[string, int]` where it
  could not ask a `Seq[int]` for its `length`. `Map(…)` and `Set(…)` are of the trait's type, and
  `HashMap(…)` and `HashSet(…)` of the class's;
- those that take any collection, such as `from` and the `flatMap` and `++` of an `Iterable`, or a partial
  function, such as `collect`;
- those that answer an iterator or another object that changes, `iterator()`, `toBuffer()`, `toArray()`;
- `foreach`, whose function is called for what it changes;
- `max` and `min` of a collection, for which `maxOption` and `minOption` stand;
- a few whose own loop has no variant, such as a list's `dropWhile`: a variant is evaluated when the
  program runs, and these would be slower for it.

An override of a pure member is pure; a member of a trait declared pure is pure in every
implementation. Purity is never inferred: it is a promise a function's callers in other packages may
build proofs on, so it is written where the function is declared.

## What a call may change

A proof of one call must know what the call leaves alone, or a fact the caller established before it
would be lost after. A function says what it may change with a **`writes` clause**:

```avin run
class Account(private var cents: long)
  invariant cents >= 0

  pure def balance -> long = cents

  withdraw(amount: long)
    require 0 <= amount <= cents
    writes cents
    ensure cents == old(cents) - amount
    cents -= amount

  deposit(amount: long)
    require amount >= 0 and cents <= long.MaxValue - amount
    writes cents
    ensure cents == old(cents) + amount
    cents += amount

transfer(from: Account, to: Account, amount: long)
  require from !== to
  require 0 <= amount <= from.balance and to.balance <= long.MaxValue - amount
  writes from, to
  ensure from.balance == old(from.balance) - amount
  ensure to.balance == old(to.balance) + amount
  from.withdraw(amount)
  to.deposit(amount)

main()
  val a = Account(10)
  val b = Account(1)
  transfer(a, b, 4)
  println(a.balance, b.balance)
```

```text output
6, 5
```

A caller holding a third account, distinct from both, knows its balance after `transfer` is what it
was before: nothing in the frame names it.

- A **target** is a field of `self` (`cents`), a field of a parameter or of a value the function can
  name (`from.cents`), a module `var`, or a whole object or mutable collection (`from`, `xs`), which
  means every field of it, or every element.
- A target covers what it names **with its parts**: the object there on entry and every object reached
  from it through fields whose declared type is a type of their own, as a class's private `Buffer` is. What
  an object holds for others, in a field whose type is a type parameter or as an element, is no part of
  it: `writes xs` lets a function add to `xs`, and not change the accounts in it.
- **`writes nothing`** is the empty frame. `nothing` stands alone in its clause, and always means this: a
  field of that name is written `self.nothing`.
- Several targets are one clause with commas, or several clauses, which add up.
- A `var` that a trait declares is a place as a class's own field is, `c.count` for a `c` of the trait's
  type or of a class that has it.
- A target is a name or a path of fields. A parameter whose value has nothing in it to change, `n: int`,
  is not one. A local function may also name a variable of the function around it.
- `writes` is a word only where a name follows it at the head of a body. A variable, a function or a
  field of that name is as it was.
- Outside the class, a target that names a private field reads as the object that holds it: to a
  caller, `withdraw` writes `account`.
- Allocation is not a write: a function may make and change new objects and return them.

**The compiler checks a `writes` clause against the body, when it compiles it**: an assignment to a
place outside the frame, or a call of a function whose frame is wider, is an error at the
assignment or the call. The check costs nothing when the program runs.

```avin
class Account(var cents: long)
  deposit(n: long) = cents += n

pay(from: Account, to: Account)
  writes from
  val a = if from.cents > 0 then from else to
  a.cents -= 1
  to.deposit(1)

main() = pay(Account(1), Account(2))
```

`a` may be `to`, so the assignment is an error, `` `pay` writes only `from`, and this assigns `to.cents` ``, and
so is the call: `` `pay` writes only `from`, and `deposit` may write `to.cents` ``.

Every object a value may be is followed: through a local, a field it was put in, a pattern, a lambda, a
local function, a `defer`, a default argument and a constructor. Where the compiler cannot tell which
object is written, it is an error and never a pass. So these are errors under a clause:

- a call of a function value that is no parameter, and a call of a method with no body seen and no clause;
- a write through an element of a collection the function was given, which no target names;
- a step of an iterator the function was given, which may run anything, and a call that writes a file.

A collection of the core library is followed to what is put in it: after `val b = Buffer(x)`,
`b(0).cents = 1` is a write of `x`. Making one, a query of one, `xs.sortBy(…)` or `xs.zipWithIndex`, and a
step of an iterator of one, `xs.iterator().map(…)`, write what the functions they are given write, and no
more; `xs ++= ys` writes `xs`. That holds while no type of the program compares, hashes or renders its values
by changing something, and for the library's own collections: one that walks an `Iterable` of the program
runs its code. What the types say has nothing to change in it, a `Vector[int]` or a class of `val`s alone, is
never written. Printing is no write.

A function parameter a body calls is no write of its own: what the function given does is counted where
it is given. `pure` with a `writes` clause that names something is an error.

Where a function declares no frame:

- **its body is seen** (a function, a final method, a private one), and its frame is what the body
  writes, worked out by the compiler, so most code never writes the clause;
- **its body is not seen** (an abstract member, a trait's, an `open` method a subclass may override,
  a binding), and a proof assumes it may write anything its arguments, `self` and module state reach.
  Writing `writes` on such a declaration is what makes calls of it provable; every override and
  implementation is then held to it, and may write less, never more.

An override may state a narrower clause of its own, and is then held to that. A `writes` on a
constructor, and one naming a [ghost field](#ghost-values), are still to come.

A pure member with no body seen, an abstract `pure def`, says what its value depends on with
**`reads targets`**, so a proof knows which writes may change it. `reads` is still to come: the compiler
refuses the clause by name. `avin prove` does not read frames yet, and reports what it does not cover as before.

## Ghost values

A **ghost** value exists only for the proof. It is checked as the program is, and then erased: it has
no storage, takes no time and leaves no trace in the program that runs.

```avin
class Ring(capacity: int)
  private val slots = Array.fill(capacity, 0)
  private var start = 0
  private var count = 0
  ghost var contents: Vector[int] = Vector()

  invariant 0 <= start < slots.length and 0 <= count <= slots.length
  ghost invariant contents.length == count
  ghost invariant for all k in 0..<count: contents(k) == slots((start + k) mod slots.length)

  pure def size -> int = count

  push(x: int)
    require count < slots.length
    writes slots, count, contents
    ghost ensure contents == old(contents) :+ x
    slots((start + count) mod slots.length) = x
    count += 1
    contents = contents :+ x

  pop() -> int
    require count > 0
    writes start, count, contents
    ghost ensure result == old(contents)(0)
    ghost ensure contents == old(contents).drop(1)
    val x = slots(start)
    start = (start + 1) mod slots.length
    count -= 1
    contents = contents.drop(1)
    x
```

A caller of `Ring` reasons about a vector, `contents`, and never about the array and the two
indices that represent it; the running program has only the array and the indices.

- **`ghost val`** and **`ghost var`** declare ghost locals, fields and module values.
- **`ghost` on a parameter** (`f(n: int, ghost bound: long)`) makes it one the caller passes for the
  proof alone; the argument is a ghost expression and is erased with it.
- **`ghost` on a function** makes a function that exists only for the proof. A ghost function whose
  result is `unit` and whose `ensure` states a fact is a **lemma**: its body proves the fact (often by
  recursion, its variant the induction), and a call of it in ghost code makes the fact available at
  that point.
- An assignment to a ghost variable, and a call of a ghost function, are **ghost statements**, erased
  with the values. `ghost assert condition` states an intermediate fact for the prover, which is
  proved and not checked.

```avin
ghost countAppend(xs: Vector[int], x: int, y: int)
  ensure count(xs :+ x, y) == count(xs, y) + (if x == y then 1 else 0)
  variant xs.length
  if xs.length > 0 then countAppend(xs.drop(1), x, y)
```

**The two worlds do not mix**, so erasing ghost code cannot change what the program does:

- code that runs never reads a ghost value: a ghost name in an ordinary expression, an argument to an
  ordinary parameter or the condition of an `if` that runs is an error;
- ghost code never writes what runs: an assignment from ghost code to an ordinary variable or field
  is an error, and ghost code calls only pure and ghost functions;
- ghost code stops: its loops and recursion have variants.

A ghost value has its declared type and that type's arithmetic: a ghost `int` overflows where an
`int` would, and the proof shows it does not. A count that may grow past any bound is a ghost
`BigInt`, which never overflows and is cheaper to prove with than a `long`.

## What a proof shows

`avin prove` turns each function into **conditions**, one for every place the program could stop or
a contract could fail, and shows each holds whenever that place is reached:

| Condition | Where |
|---|---|
| A precondition | at every call, for the callee's `require` clauses (and the inherited ones) |
| A postcondition | on every way out of the body, for each `ensure` |
| An invariant | after construction and after every call and assignment from outside, for a class's; on every value made, for a data type's; after each message, for an actor's |
| A loop invariant | before the loop, and after each pass on the way back to the test |
| A variant | at the head of each pass, and at each call around a recursion |
| A ranged or predicate type's rule | at every entry into the type |
| **Integer overflow** | at every `+`, `-`, `*`, `/`, `div`, `mod`, `rem`, unary minus, `abs` and conversion between integer types that traps on overflow |
| Division by zero | at every `/`, `div`, `mod` and `rem` |
| An index | at every index, slice and `updated` of a collection, string or array |
| A failed unwrap | at every call of an `Option` or `Result` method that traps on `None` or `Err` |
| An `assert` | where it stands; it is then a fact for the code after it |
| `fail(message)` or another trap called | unreachable: the call must never run |
| A clause's own operations | each clause must itself never trap (its indices in range, its arithmetic within its type) |
| A frame | checked by the compiler, never by the prover |

What a proof does **not** show: that memory suffices (allocation can always fail), that the stack
is deep enough for a recursion, the precision of `real` arithmetic beyond what IEEE 754 itself
guarantees, and, where a function has no variant, that it stops.

### Integer overflow

Integer overflow is one condition among the others, and usually the first a proof meets. Each
arithmetic operation of `int` and `long` must be shown to stay within its type, from what the
function knows at that point: its preconditions, its loop invariants, the ranged types of its values,
and the postconditions of the calls it made. The wrapping and saturating operators (`+%`, `+|` and
their families) cannot trap and give the proof nothing to show.

That is why a contract written for checking is usually the contract a proof needs. `factorial`
already carries the bound that makes its multiplication safe:

```avin
factorial(n: int) -> long
  require 0 <= n <= 20, "the factorial overflows a long past 20"
  ensure result >= 1
  variant n
factorial(0) = 1
factorial(n) = long(n) * factorial(n - 1)
```

`long(n) * factorial(n - 1)` is within `long` only because `n <= 20` and the result of
`factorial(n - 1)` is at most 19!; a proof needs that second fact from the callee, so it is a
postcondition the function states (`ensure result <= 2432902008176640000`, or the exact
`result == product(1..n)` with a pure `product`). A proof that fails for want of it says so:

```text
factorial.avin:6:15: cannot prove that `long(n) * factorial(n - 1)` stays within long
  known of `factorial(n - 1)`: result >= 1 (its ensure on line 3)
  for example: n = 20, factorial(n - 1) = 9223372036854775807
```

The example the prover gives is one its knowledge allows, not one a run could reach: here it shows
that `factorial`'s own contract is too weak for a caller, which is the most common reason a proof
fails.

## `avin prove`

```sh
avin prove
avin prove app/search.avin
avin prove binarySearch "Account.*"
avin prove --prover z3 --timeout 20
avin prove --status
```

`avin prove` proves the current program or package, or the files and declarations named (a name, a
qualified name or a pattern). For each declaration it prints one line, proved or not, and for each
condition not proved the place, the condition in words, what was known there, and a counterexample
when a prover gives one. It ends with the counts: conditions proved, not proved, timed out, and
loops and recursions without a variant.

The first argument that names an existing file or directory says which program is meant, as for
`avin run`, and every such argument selects the functions written there. Any other argument is a name, a qualified name, or a pattern in which `*` stands for any text, and one that matches no declaration is a mistake. With no name, every function of the program is proved
but its tests, which are proved when named. A function that a selected one calls is proved in the same
run and shown as `inc (called)`, since the proof rests on its contract.

| Flag | Meaning |
|---|---|
| `--prover names` | the provers to try, in order, as Why3 names them; default: each of CVC5, Z3 and Alt-Ergo that Why3 has configured, in that order |
| `--timeout seconds` | per condition and prover; default 5 |
| `--memory MiB` | per prover at work; default 1000. One that holds more is stopped, and has not answered |
| `--jobs n` | functions proved at once, each by one run of Why3; default half the machine's cores |
| `--why3 path` | the `why3` executable |
| `--status` | which declarations the [proof record](#the-proof-record) holds and whether each is current, without running Why3 |
| `--emit dir` | write the WhyML it gives Why3 into `dir`, to read or to prove by hand in Why3's own tools |

A condition is proved when any prover proves it. `avin prove` splits each function's conditions into
one goal per place, so a failure names one operation or one clause rather than a whole function.

The exit status is **0** when every condition is proved, **1** when one is not (a failed or timed-out
condition, or a ghost clause unproved), and **2** when proving could not start: Why3 is missing or too
old, no prover is configured, or the program does not compile. A selected declaration that is not
supported, and a proof that assumes a contract not proved in the same run, also make it 1, so 0 always
means that everything selected was proved.

What a prover said of a condition not proved stands below it, and one stopped for time or for memory has
said nothing of whether it holds:

```text
  (Z3: timed out after 5 s, Alt-Ergo: stopped at 1000 MiB of memory)
```

A counterexample is shown only when a prover answers that the condition is false, never when it gives
up; of CVC5, Z3 and Alt-Ergo, the last never answers so.

**Preconditions that contradict each other** would make every condition of a body true. `avin prove`
asks whether the `require` clauses of each function can all hold, and where a prover shows that they
cannot, the function is not proved:

```text
never: not proved: its `require` clauses cannot all hold, so nothing was shown of it
```

### What `avin prove` covers

A function is proved when its parameters, its result and everything in its body are among these:

- `int`, `long`, `bool` and `unit`, and ranged types over `int` and `long`;
- tuples, `Option`, and the program's own `data` types (see below);
- `Vector` of any type covered;
- `Buffer` and `Array` of any type covered that is not itself one of them (see
  [collections that change](#collections-that-change));
- `val` and `var` locals, assignment, `if`, `match` and `is` on those types, clausal definitions, early
  `return`, `assert` and `fail`;
- the integer, comparison and logical operators, `<`, `<=`, `>` and `>=` of tuples of integers and `bool`s
  among them, the wrapping, saturating and bitwise ones included,
  and the conversions between `int` and `long`;
- `require` and `ensure`, with `result` and `old`;
- `implies`, and `for all` and `for some` over ranges, stepped ones included, and over the elements of a
  `Vector` or an `Option`, in clauses and in running code;
- the members of `Vector`, `Option` and ranges listed below;
- `while`, `loop` and `do … while`, with `break`, `continue`, `else` and a `return` from inside, and `for`
  over a range, a stepped one written in place included, and over a `Vector`, a `Buffer` or an `Array`;
- calls of functions, by their contracts. A function that calls itself is proved by its own contract,
  which shows what holds if the call returns. Its `variant` shows that it does; without one the report
  adds that termination is not proved.

```avin run
half(n: int) -> int
  require n >= 0
  ensure result * 2 <= n
  ensure n - 1 <= result * 2
  n / 2

main()
  println(half(7))
```

```text output
3
```

`avin prove half` answers:

```text
half: proved, 7 conditions
```

**A pure function** of the program may be called in a clause, and there is its value: the one a call
in running code answers. A proof uses its definition, where its body can be said as a value (operators,
`if`, `match`, clauses, `val`s, the members below, quantifiers and calls of pure functions, itself
included), and its contract always. One whose body loops, assigns a variable or returns early is known by its
contract alone.

```avin run
// The sum of the integers from 1 to `n`.
pure sumTo(n: int) -> long
  require 0 <= n <= 1000
  ensure 0 <= result <= 1000 * long(n)
  variant n
  if n == 0 then 0 else sumTo(n - 1) + long(n)

total(n: int) -> long
  require 0 <= n <= 1000
  ensure result == sumTo(n)
  var sum: long = 0
  for i in 1..n
    invariant sum == sumTo(i - 1)
    sum += long(i)
  sum

main()
  println(total(100))
```

```text output
5050
```

- **A call in a clause is checked as one in running code is**: its `require` clauses must be shown to hold
  there, and that the function does not trap is a condition of its own proof.
- **The value is the mathematical one**, with no width, so it is the machine's wherever no operation
  overflows, which the function's own proof shows.
- **A recursion is known only as far as its variant goes down.** The value at some arguments is told from
  the values at a smaller variant, and from no others, so a function that never ends has a value of which
  nothing is known, rather than one that contradicts itself.
- **A function's own contract** may be used in its proof at a smaller variant only, and so may that of each
  function that comes back to it, by its body or by its clauses.

A method of a data type, and of an `object` that holds no values and extends nothing, is called in a clause
as a function is. A clause may not call a function not declared `pure`, a generic one, or a method of any
other class, whose fields a proof does not know. Nor may it call one whose answer depends on what can
change, a `Buffer` or an `Array` it is given or a `var` of the module that it or a function it calls reads:
the same call may answer differently after a write. Running code may call one, and knows its contract alone.

**A loop** is known by its invariants. At the head of a pass nothing is known of the variables the loop
writes but that each holds a value of its type, and what the invariants say of them; of every other
name all that was known before the loop still is. So an invariant must say what the passes keep true of
each variable the code after the loop relies on. After the loop its invariants hold and its test has
failed, and after a `break` what held where the `break` stands.

```avin run
// The position of `k` in `xs`, which ascends, or -1.
binarySearch(xs: Vector[int], k: int) -> int
  require for all i in 0..<xs.length, j in 0..<xs.length: i <= j implies xs(i) <= xs(j)
  ensure result == -1 and not xs.contains(k) or (0 <= result < xs.length and xs(result) == k)
  var lo = 0
  var hi = xs.length
  while lo < hi
    invariant 0 <= lo <= hi <= xs.length
    invariant for all i in 0..<lo: xs(i) < k
    invariant for all i in hi..<xs.length: xs(i) > k
    variant hi - lo
    val mid = lo + (hi - lo) / 2
    if xs(mid) == k then return mid
    if xs(mid) < k then lo = mid + 1 else hi = mid
  -1

main()
  println(binarySearch([2, 3, 5, 7, 11], 7))
  println(binarySearch([2, 3, 5, 7, 11], 4))
```

```text output
3
-1
```

`avin prove binarySearch` shows all of it: every index is in range, no sum overflows, the answer is
right, and the loop stops. With `hi = mid - 1` in the last line, which passes over an element, it says

```text
search.avin:8:5: cannot prove that `0 <= lo <= hi <= xs.length` holds after every pass, the loop's invariant
search.avin:10:5: cannot prove that `for all i in hi..<xs.length: xs(i) > k` holds after every pass, the loop's invariant
```

What a `for` keeps of its own, that its variable is an element of its range, needs no invariant. Where a
`while` or a `loop` has no `variant`, the function's line says so, and so does that of a function that
calls it:

```text
down: proved, 2 conditions; termination not proved: the loop at down.avin:4:3 has no variant
```

**A data type** is covered when it is no more than its parts: each of them is of a type covered, and the
type has no `invariant`, no `Eq` or `Hash` of its own and no variant that fixes its type arguments. It
may hold itself directly, as a chain does, but not inside a `Vector` or another type.

**These members** may stand in running code and in clauses:

| On | Members |
|---|---|
| `Vector` | `length`, `size`, indexing, `==`, literals, `isEmpty`, `nonEmpty`, `head`, `last`, `contains`, `forall`, `exists`, `map`, `filter`, `distinct`, `take`, `drop`, `slice`, `updated`, `:+`, `++`; `indices` as the domain of a quantifier; `sum` of `int` or `long`; `sorted` of integers, `bool`s and tuples of them |
| `Option` | `isDefined`, `isEmpty`, `nonEmpty`, `get`, `getOrElse`, `contains`, `forall`, `exists`, `==` |
| a range written in place | `forall`, `exists`, `by` |

The function given to `forall`, `exists`, `map` or `filter` is written in place, and its body is a
contract expression, or it is a pure function named, as in `xs.forall(isSmall)`. A range or a function kept
in a name is not covered.

```avin run
// The first of `xs` above `limit`, and how many there are.
above(xs: Vector[int], limit: int) -> (Option[int], int)
  ensure result.0.forall(x -> x > limit and xs.contains(x))
  ensure result.1 <= xs.length
  val found = xs.filter(x -> x > limit)
  if found.isEmpty then (None, 0) else (Some(found.head), found.length)

main()
  println(above([3, 8, 9], 5))
```

```text output
(Some(8), 2)
```

#### Collections that change

Two names may be one `Buffer` or one `Array`, and a proof takes them so unless it knows better: a write
through one is a write to both. What tells them apart is `!==` in a `require`, or that one was made after the
other was there.

```avin run
// Moves the last of `from` to the end of `to`.
move(from: Buffer[int], to: Buffer[int])
  require from !== to and from.nonEmpty
  ensure from.length == old(from.length) - 1
  ensure to.toVector == old(to.toVector) :+ old(from.last)
  to += from.remove(from.length - 1)

main()
  val a = Buffer(1, 2)
  val b = Buffer(3)
  move(a, b)
  println(s"$a $b")
```

```text output
[1] [3, 2]
```

Without `from !== to`, neither clause is proved.

| On | Members |
|---|---|
| `Buffer` and `Array`, in clauses and in running code | `length`, `isEmpty`, `nonEmpty`, indexing, `head`, `last`, `contains`, `forall`, `exists`, `toVector`, `indices`, `===`, `!==` |
| the same, in running code alone | `b(i) = x`; literals, `Buffer()`, `Buffer(…)`, `Array(…)`, `empty`, `from` a vector or another of them, `Array.fill` and `Array.tabulate` |
| `Buffer`, in running code alone | `+=`, `append`, `addOne`, `remove` of one index, `clear` |

`old` keeps a value, so a clause compares `old(b.toVector)` or `old(b.length)`, never `old(b)`.

**A call** is known to write the parameters that the function's body writes, by itself or through what it
calls, and nothing else there was before it. Of what it writes its `ensure` clauses say all that is known. A
function that may write a module's value, or whose body is not seen, may have written every collection, and so
may one that the compiler cannot follow to the end: one that makes a `Buffer(…)` or an `Array(…)` of elements
given in place is so taken, where one that fills a `Buffer[int]()` is not. What a call answers is known to be new where the body shows it. An array keeps its length whatever is called.

**A loop** keeps what it does not write: at the head of a pass every collection is as it was before the loop,
but for those the pass writes and those made in it. Of these the invariants must say what stays true.

**A `for`** over a `Buffer` or an `Array` reads it as it goes, so a body that changes an element not yet
reached changes what the loop gives. Where the body may add elements to the buffer or take some out, the
function's line says that the loop is not shown to stop.

**An object may be held** in a `Vector`, a `Buffer`, an `Array`, a tuple, an `Option` or a data type, be it a
collection or an object of a class. What is held is the object and not what it holds, so two elements may be
one object, and one element may be what a name holds. A write through an element is taken to be a write to any
object of its type that was there before, unless the proof shows which are not it, and so is any write a call
or a loop makes through one. A new object is none of those already held.

```avin run
// Adds `x` to the row at `i` and leaves the other.
addTo(rows: Vector[Buffer[int]], i: int, x: int)
  require rows.length == 2 and rows(0) !== rows(1)
  require 0 <= i < 2
  ensure rows(i).toVector == old(rows(i).toVector) :+ x
  ensure rows(1 - i).toVector == old(rows(1 - i).toVector)
  rows(i) += x

main()
  val rows = [Buffer(1), Buffer(2)]
  addTo(rows, 1, 3)
  println(rows)
```

```text output
[[1], [2, 3]]
```

Without `rows(0) !== rows(1)` the second clause is not proved.

`Array.tabulate(n, i -> …)` makes an element for each index. Where the function's body is a new collection, as
in `Array.tabulate(n, _ -> Buffer[int]())`, the elements are all new and all different. Otherwise the body is
a contract expression. `Array.fill(n, x)` evaluates `x` once, so its elements are all one object.

Values that hold objects are not compared: `==`, `contains` and `distinct` of them are not covered, since two
objects may be equal and not be one.

Not covered, and named in the report: every other member that changes one; `==` between collections that
change; a function value that changes one; and an element that `tabulate` makes by a class's constructor.

#### Objects of classes

An object of a class is known by its fields, and two names may be one object, as with a collection. A write
through one name is seen through every other, `===` and `!==` tell objects apart, and `==` does the same where
the class has no equality of its own.

```avin run
class Account(private var cents: int)
  invariant cents >= 0

  pure def balance -> int = cents

  withdraw(amount: int)
    require 0 <= amount <= cents
    ensure cents == old(cents) - amount
    cents -= amount

  deposit(amount: int)
    require amount >= 0 and cents <= int.MaxValue - amount
    ensure cents == old(cents) + amount
    cents += amount

transfer(from: Account, to: Account, amount: int)
  require from !== to
  require 0 <= amount <= from.balance and to.balance <= int.MaxValue - amount
  ensure from.balance == old(from.balance) - amount
  from.withdraw(amount)
  to.deposit(amount)

main()
  val (a, b) = (Account(5), Account(1))
  transfer(a, b, 2)
  println(s"${a.balance} ${b.balance}")
```

```text output
3 3
```

**A class is covered** when it is final, with no type parameter, no superclass, no trait, no `derives`, no
`lazy` field and no annotation. A field of a type that is not covered is refused only where it is read or set.

**A `val` never changes**, so what is known of one outlives every call and every loop. What a `var` holds is
kept over a call or a loop as a collection is: where the object is none that the call or the loop writes.

**An invariant is part of a contract**, never taken to hold of every object there is. A function requires the
invariants of each object it is given, and promises them again of each and of the object it answers, with those
of the objects their fields hold, and not those of objects held in a collection or another value: what a function
needs of these stands in a `require`, as in `accounts.forall(a -> a.cents >= 0)`. So they are shown at every call, a method's call of a public method of its own
among them, where the running program checks nothing. A clause that reads only `val`s cannot stop holding,
so of an object the function was given it is not shown again after a call or at the end. A private method is given its own object as it is:
what it needs of it stands in a `require`, and what it leaves in an `ensure`.

**A constructor** can state nothing of what it is given, so its steps and its class's invariants are shown at
each call that makes an object, and its own line says so:

```text
Account: a constructor, shown at each call that makes an object
```

**A pure method** that reads a `var` field stands in a clause for what its body says there.

An index, a slice, the `head` or `last` of a vector, the `get` of an option and the step of a range are
conditions, and so is every partial total of a `sum`, which traps where one leaves the type. What a
quantifier or a function written in place does must be shown not to trap **for every element**, even for
one that a run stopping sooner would not reach.

Any other construct makes the function **not supported**. The report names the first one and its
place, the function counts as not proved, and the others are proved as usual:

```text
total: not supported: a value of type `Buffer[string]`, at sum.avin:3:9
```

The contract of a function that is not supported or not proved may still be used by its callers, as
an assumption that their lines show: `assuming the contract of `total`, which is not supported`. A line
also names the contracts that the functions it calls rest on in their turn: `assuming the contract of
`total`, which a function it calls rests on and which is not supported`. A pure function that a clause calls
is named in the same way. Where the contracts of pure functions not proved contradict what they are defined to
be, nothing is shown of the function that uses them:

```text
use: not proved: its `require` clauses and the contracts of the pure functions its clauses call cannot all hold, so nothing was shown of it, assuming the contract of `lies`, which is not proved
```

### Finding Why3

`avin prove` runs Why3 as a separate program; nothing of Why3 or of its provers is linked into the
compiler or shipped with it. It looks for, in order: `--why3 path`, the `AVIN_WHY3` environment
variable, and `why3` on `PATH`. It needs Why3 1.7 or later, asked with `why3 --version`, and at least
one prover that Why3 has detected (`why3 config detect`). The provers are found by Why3 and
configured in Why3's own file; `avin prove` reads which ones Why3 knows and tries them in the order
above. It runs them by a copy of that configuration, in which each is started by a small program that
watches its memory, and never changes the file.

**Without Why3**, every other command is unchanged: `avin build`, `avin check`, `avin test` and
`avin doc` need no prover, a proof record already in the package is honoured, and `avin prove`
alone stops with exit status 2 and a message naming what was missing and how to install it.

### The proof record

`avin prove` writes what it proved to **`avin.proof`**, beside `avin.hocon`: one line per
declaration whose every condition was proved, holding its qualified name and a hash of what its
proof rested on — the declaration's conditions as given to Why3, the contracts of everything it
calls, and the compiler's version. The file is text, kept in version control, and changes only when
`avin prove` runs.

A build reads it: a declaration whose hash still matches is compiled **as proved**, with the checks
of the [next section](#what-a-proof-removes) left out. A declaration that changed, or whose callee's
contract changed, no longer matches and is compiled with every check, so a stale record makes a
program slower, never wrong. A checkout built on a machine with no Why3 is the same program as on the
machine that proved it.

A dependency's record is honoured only when the manifest says so for that dependency
(`trustProofs = true`): a forged record would remove a check that can fail, and a package is trusted
for its proofs only by a deliberate line.

## What a proof removes

A proved check cannot fail, so the compiler leaves it out, as [contracts](/spec/contracts/#cost)
already let it leave out a check it has shown cannot fail. Nothing a program can observe changes.

| Check | Left out when |
|---|---|
| A `require` | at a call from a proved declaration, which calls the function's **unchecked entry**; a call from code not proved, or from another package, enters through the checked entry, which checks and then runs the same body |
| An `ensure` | the function is proved |
| A class, data or actor invariant | the methods, constructors or handlers that must re-establish it are proved |
| A `within` or `where` entry | the entry is in a proved declaration |
| A loop invariant, a variant | the loop's or the function's declaration is proved |
| A quantifier in a clause | with the clause that holds it |
| Integer overflow | the operation is in a proved declaration: it is emitted as plain machine arithmetic |
| Division by zero, an index, an unwrap | likewise: an index proved in range reads the element directly |
| An `assert` | the declaration is proved |

Beyond removing checks, **a proof's facts are passed to the code generator**: where a loop invariant
or a precondition bounds a value (`0 <= i < xs.length`), the generated code carries that range as an
assumption the optimizer may use, to remove further tests and to vectorize.

There is still no switch that turns checking off: a check goes only where a proof, recorded and
current, shows it cannot fail.

## The translation to WhyML

`avin prove` gives Why3 one WhyML module per Avin module, and one more for each function whose clauses or calls
name a pure function, so that what is assumed of it is known to no other proof. They are built from the
checked program, so what a prover sees is what the compiler compiles: overloads resolved, defaults
filled, operators as the methods they call.

| Avin | WhyML |
|---|---|
| `int`, `long` | `mach.int.Int32`, `Int64`: bounded integers whose operations carry their overflow condition |
| `BigInt` | `int`, the mathematical integers |
| `div`, `mod` | floored division and remainder, defined in avin's prelude theory; `rem` and `/` on integers as `ComputerDivision` |
| `real` | `ieee_float.Float64` |
| `bool`, `char`, `byte`, `string` | `bool`, and abstract types with the core library's pure members as functions |
| a data type, `Option`, `Result`, a union | an algebraic type; a data invariant is the type's invariant |
| a ranged or predicate type | its base, with the rule as a condition at every entry and a fact at every read |
| a distinct type | a new abstract type with its conversion to and from the base |
| `Vector`, `List`, an immutable collection | `seq` and the theories of finite sequences, maps and sets; an integer inside one, or inside a data type, is an `int` known to lie within its type |
| `Array`, `Buffer` | a reference, an `int`, into a heap: one map for each type from references to sequences, so two names may be one object and a write through one is seen through the other; a new object's reference is greater than all before it |
| a class | a reference, with one map for each `var` field, and for each `val` a function of logic from references to values; an object is numbered when its last field is set |
| another mutable collection | as a class |
| a pure function | a `function` or `predicate` over mathematical integers with its definition, or with its contract where its body is not seen; a recursion is an axiom in which a call stands only where the variant is smaller |
| another function | a `let` function with its contract; with its frame as `writes` on the heap maps it may change |
| `require`, `ensure`, `variant`, loop clauses | `requires`, `ensures`, `variant`, `invariant` |
| `old(e)` | `old e` |
| a quantifier | `forall` and `exists` over the binder's values |
| ghost values, functions and statements | `ghost` declarations; a lemma as a `lemma` function |
| a call of an overridable member | its declaration's contract and frame, whichever implementation runs |
| a binding to Sysl or C | a `val` with its contract and frame, trusted |

The heap of maps is what lets a proof speak of objects as Avin has them, shared and aliased: a frame
`writes from, to` says that every map is unchanged except at `from` and `to`, and `from !== to` is
what a proof needs to tell them apart.

## Trust

A proof rests on what it is not asked to prove, and Avin keeps that list short and visible:

- **A binding's contract is assumed.** A Sysl or C function has no Avin body to prove, so its
  `require`, `ensure` and `writes` are taken as written; the binding's run-time checks of its
  contract stay in every build.
- **`@trusted` on a declaration** says its body is not proved: `avin prove` takes its contract as
  given at every call and lists the declaration as trusted in its report. Its own checks stay.
- **The core library's pure members** are given to Why3 by a hand-written theory that says what
  `length`, indexing and the rest mean; its correctness is the library's, tested as every claim of
  this specification is. Most members are defined over sequences. `distinct`, `sorted`, `filter` and
  `sum` are given by their properties, each of which is proved of a function defined as the library defines it, so the
  theory cannot contradict itself. A module that uses no vector is not given it.
- **A pure function's definition** rests on nothing: Why3 checks one that does not come back to itself, and one
  that does is told only from values at a smaller variant, which no program can make contradictory. **Its
  contract** rests on its own proof, and every function using it says so where there is none.
- **What a call writes** where no `writes` says it is what the compiler works out of the body, which errs
  by naming too much. What a loop writes is not trusted: Why3 reads it from the loop, and what the loop is
  said to keep is shown.
- **A vector, a buffer or an array has at most 2147483647 elements**, since its `length` is an `int`. An operation that would
  make a longer one does not answer, as one does not where memory is used up, and a proof shows neither.

## Threads

A proof is of one thread's run. It holds for a class's methods when no other thread writes the
object during a call: true of an object only one thread reaches, of an actor's state, which only its
turn touches, and of an object under its lock for the whole call. An actor's handlers are proved one
message at a time, each assuming the actor's invariants and re-establishing them.

## Cost

| Form | Cost when the program runs |
|---|---|
| A quantifier over a range or collection | a loop over the domain, each time the clause is checked, until a value decides it |
| A loop invariant | its condition at every test of the loop |
| A loop variant | the measure and a comparison per pass, and a slot holding the last value |
| A recursive variant | the measure as the function is entered, and over the arguments with a comparison per call around the recursion |
| `pure` | nothing: it restricts what the body may do |
| `writes`, `reads` | nothing: the compiler checks them |
| A ghost clause, value, parameter, function or statement | nothing: erased |
| A check in a proved declaration | nothing: left out |

A quantified clause costs its loop, so a contract that is checked costs what it says: an
`ensure for all i in 0..<result: …` on a search reads every element before the result. Where that
cost matters and the clause will be proved, it is a ghost clause; where it matters and the function
is proved, the check is gone anyway.

## Diagnostics

| Mistake | Diagnostic |
|---|---|
| A quantifier over a type in a checked clause | `` `for all n in int` cannot be checked when the program runs; write `ghost ensure` to have it proved instead `` |
| A ghost value in a checked clause | `` this clause reads the ghost value `contents`, which the running program does not have; write `ghost invariant` `` |
| A ghost value in running code | `` `contents` is ghost and exists only for the proof; code that runs cannot read it `` |
| Ghost code writing what runs | `` ghost code cannot assign `count`, which the running program has `` |
| A call of an ordinary function in ghost code | `` ghost code calls only pure and ghost functions, and `log` is neither `` |
| A pure function writing a field | `` `size` is pure and cannot assign `count` `` |
| A pure function calling one that is not | `` `size` is pure and cannot call `refresh`, which is not `` |
| A pure function changing an object it was given | `` `fills` is pure and cannot call `addOne` on an object it did not make: that changes the object `` |
| A pure function given a function that is not | `` `passes` is pure and cannot give `applied` `noisy`, which is not `` |
| A recursion with no variant in a pure function | `` `fact` is pure, so it must stop: it calls itself here and needs a `variant` `` |
| `pure` before what is no function | `` `pure` marks a function, a method or a `def`, and a value takes no `pure`: remove it `` |
| A loop with no variant in a pure or ghost function | `` `count` is pure, so it must stop: this `while` needs a `variant` `` |
| A variant that is not an integer or a tuple of integers | `` a variant is an integer, or a tuple of integers compared in order; found `string` `` |
| Variants of different shapes around a recursion | `` `even` and `odd` call each other, so their variants must have the same shape: one integer, or tuples of one length `` |
| A function without a variant around such a recursion | `` `up` and `down` call each other, and `up` declares a variant, so `down` needs a `variant` too `` |
| A variant on an override of a member that has one | `` an override takes the `variant` of the member it overrides, `Tree.height`, and declares none `` |
| A call through a member without the caller's variant | `` this call may come back to `height`, whose variant `Tree.height` does not declare; declare the `variant` there `` |
| A recursive function passed by its name | `` `weight` can come back to `weight`, and a call of it as a value does not check its variant; pass a lambda that calls it `` |
| A function's variant after a statement | `` a `variant` clause stands at the head of the body, before any statement `` |
| A variant with a message | `` a variant takes no message; its failure says how it failed `` |
| A second variant | `` a loop has one `variant`; measures compared in order are a tuple, `variant (a, b)` ``, or `` a function has one `variant`; … `` |
| A variant on a `for` | `` a `for` stops when its source is used up, so it takes no `variant` `` |
| A loop clause after a statement | `` an `invariant` stands at the head of the loop's body, before any statement `` |
| A `for` invariant naming the element of a collection | `` between passes of a loop over `items` no element is current; loop over `items.indices` to name a position ``, or where the collection has no `indices`, `` …; count the passes in a `var` to name a position `` |
| `old` in a loop's clause naming a local | `` `old(r)` is evaluated on entry, before `r` has a value; bind what it reads to a `val` before the loop `` |
| `old` in a loop that is in no function | `` `old(…)` is a value on entry to a function, and this loop is in none; bind the value to a `val` before the loop `` |
| A write outside the frame | `` `withdraw` writes only `cents`, and this assigns `limit` `` |
| A call with a wider frame | `` `transfer` writes only `from` and `to`, and `audit` may write `log` `` |
| A target that is no place | `` `n` does not change: it is given its value once, and an `int` has nothing in it to change `` |
| A `writes` after a statement | `` a `writes` clause stands at the head of the body, before any statement `` |
| A `reads` clause | `` a `reads` clause is not checked yet, so it cannot be written; leave it out `` |
| An override writing more than its member | `` `Savings.withdraw` may write only what `Account.withdraw` declares, `cents`; it also writes `fees` `` |
| `old` naming a quantifier's variable | `` `old(xs(k))` is evaluated on entry, before `k` has a value; write `old(xs.toVector)(k)` `` |
| `implies` as a name | `` `implies` is an operator, `a implies b`, and cannot name a function `` |
| A failed run-time variant | trap: `` variant failed: `hi - lo` was 3 and is now 3 ``, `` variant failed: `(a, b)` was 4, 0 and is now 4, 3 `` or `` variant failed: `b` is -1 `` |
| A failed loop invariant | trap: `` loop invariant failed: `0 <= lo <= hi`; `lo` was 3, `hi` was 2 ``, or the clause's message: `` loop invariant failed: no room left `` |
| A `for` variable with no value past its range | trap: `` after the last pass `i` reads one past the end of its range, which no `int` is `` |
| `avin prove` with no Why3 | `` avin prove needs Why3 1.7 or later: none found through --why3, AVIN_WHY3 or PATH `` (exit 2) |
| Contradictory preconditions, given to `avin prove` | `` never: not proved: its `require` clauses cannot all hold, so nothing was shown of it `` (exit 1) |
| A construct `avin prove` does not cover | `` total: not supported: a loop, at sum.avin:3:3 `` (exit 1) |
| A name that matches no declaration | `` no declaration here is named `nothing` `` (exit 2) |
| `avin prove` with Why3 but no prover | `` Why3 has no prover configured; install CVC5, Z3 or Alt-Ergo and run `why3 config detect` `` (exit 2) |
