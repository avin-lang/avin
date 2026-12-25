---
title: Contextual parameters
summary: given values and using parameters carry a context — a transaction, a logger, a request — through the calls that need it, resolved lexically at compile time.
weight: 21
---

Some values belong to the work in progress rather than to any one call: the database transaction a
request runs in, the logger it writes to, the request's own identity, the clock a test controls.
Every function on the way down needs to pass them on, and most of those functions do nothing else
with them. A **contextual parameter** is such a value. A function declares it after `using`, a
caller declares a **`given`** of its type, and each call finds it without its being written:

```avin
import app.db.{Db, Row, Transaction}

insert(row: Row, using tx: Transaction) = tx.execute("insert into rows values (?, ?)", row.values)

saveAll(rows: Vector[Row], using tx: Transaction)
  for row in rows do insert(row)

main()
  val db = Db.open("app.sqlite")
  given tx = db.begin()
  saveAll(loadRows())
  tx.commit()
```

`saveAll(loadRows())` passes `tx` to `saveAll`, and inside `saveAll` the parameter `tx` is itself a
given, so `insert(row)` passes it on. Each filled argument is decided by the checker and compiled as
if it had been written; nothing is looked up at run time.

## What givens are for

**A given is a value of the program's context, never a conformance.** Which methods a type has, how
it compares, hashes, displays or encodes, is answered by its [impl](/spec/declarations/#impl) and
asked for by a [bound](/spec/generics/#bounds), coherently: one answer per trait and type,
everywhere. Givens do not take part in that:

- **A bound is never met by a given, and a given never changes what a bound finds.** `[T: Ord]`
  calls `T`'s own `compare`, whatever givens are in scope.
- **A contextual parameter's type names no type parameter**, of its function or of an enclosing
  class, trait or impl: `using codec: Codec[T]` is an error. Its type is fixed where the function is
  declared, so every call resolves it the same way at every instance. What a type parameter needs
  of its argument is a bound, and a value whose type depends on one is an ordinary parameter.
- **A given has no type parameters.** A given is a value, and no value in Avin is generic.
- **A given's type is a type of the program's own kind**: a class, an object's type, a trait used as
  a type, a `data` type or an [opaque type](/spec/declarations/#opaque-types), with closed type
  arguments (`Pool[Connection]`). A built-in type, a
  tuple, a function type and a union are refused: a given `int` would be given wherever any `int`
  is asked for. So are the standard library's types that hold plain values, which say no more of what
  they are for: a collection, mutable or not (`Vector[int]`, `Map[string, int]`, `Buffer[string]`,
  `Seq[int]`), a range, an `Option`, an `Either`, a `Result`, and a `BigInt`, `BigDecimal`, `Rational`,
  `Complex` or `Quaternion`. A type of its own says it: `data Limits(values: Vector[int])`. The
  library's other types, a `Writer` or a `Logger`, are givens as the program's are. A trait that mentions `Self` or has static members is a bound and not a type, so it
  is no given's type either.

An ordering other than a type's natural one is an argument of the one call it belongs to
(`sortWith`, `sortBy` with `Reverse`), not a given: it is a decision about that sort, not part of the
surrounding work.

## Declaring a given

```avin
given tx = db.begin()
given log: Logger = FileLogger("app.log")
```

`given name = value` declares a `val` named `name` that is also a given; `given name: Type = value`
gives its type, which is then the given's type. A given is a `val`: it is never reassigned, and
mutable context is an object whose own state changes.

- **Every given has a name.** The name is how a call passes the value explicitly, how a diagnostic
  names it, and how another file imports it.
- **A given is declared in a block, at a module's top level, or in an object's body.** In a block it
  is in scope from its declaration to the end of the block, as a `val` is; at the top level, in
  every file of its module; in an object's body, in that body. A class, actor, trait, impl or
  `data` body declares none: a class or an actor takes its context as `using` parameters of its
  constructor (below).
- **A given is not in scope in its own value**, so `given reqLog = log.child(id)` reads the `log`
  given of an outer scope.
- **One scope declares one given of a type.** A second given of the same type in one block, at one
  module's top level or in one object's body is an error at the second.
- A module or object given is made when that module's values or that object are, in the same order.
  `private` keeps a module's given to its module.
- **`given` is a keyword only where it begins a given**: at the start of a statement in a block, and
  where a declaration starts at a module's top level or in an object's body, before a name and its
  `:` or `=`. Elsewhere it is an ordinary name, so `args.given("out")`, `given = 3`, a function
  `given(x)` and a field named `given` are unaffected. `given` before `val` or `var` is reported as
  one, and before a type (`given Logger(…)`, `given Box[int] = …`) as a given written without a name
  of its own.
- **A given is not named for a type.** `given Logger = …` and `given Logger: Log = …`, where
  `Logger` is a type in scope, are the same mistake, a given without a name of its own. A
  capitalized name that is no type's (`given Default = …`) names a given as any name does.

## `using` parameters

```avin
log(message: string, level: Level = Level.Info, using logger: Logger) = logger.write(level, message)

class OrderService(using db: Db, logger: Logger)
  place(o: Order)
    log(s"placing ${o.id}")
    db.transaction(using tx -> insert(o.row))
```

`using` marks every parameter after it as contextual. The section comes last in the list, after any
repeated parameter, and each of its parameters has a name and a type (in a lambda, the type may be
inferred). `using` is a keyword only where it is followed by a parameter's name in a parameter list;
a parameter named `using` (`using: Mode`) is still one.

- **Functions, methods, static members, extensions' methods, class constructors and actors' parameter
  lists take a `using` section.** A `data` variant, `main`, a `@test` function or hook, a `@sysl` or
  `@c` binding, and a function with no parameter list take none.
- **Inside the body a contextual parameter is a given**, at the level of the function's parameters,
  so calls in the body pass it on. A class constructor's contextual parameters are private fields,
  and givens in its field initializers and methods, so they are written without `val`, `var` or
  `private`; an actor's are givens in its body and its `receive`.
- A contextual parameter is passed by name, so it has a name, and it is a value already made, so it
  is neither by-name (`-> T`) nor repeated.
- **A trait's method with a `using` section is implemented with the same section**: the same names
  and types, in order, as an override takes its method's parameter types. A call through the
  trait's type or a bound resolves the section where it is written.
- A function written as [clauses](/spec/declarations/#clauses) writes its `using` section on its
  signature line; the clauses match the other parameters, and each clause's body has the givens,
  by name too: `describe(n: int, using tx: Tx)` is followed by `describe(0) = …`.
- A contextual parameter may have a **default**, used where a call finds no given:
  `now(using clock: Clock = SystemClock) -> Instant`. The default is evaluated where the function is
  declared, as every default is, and sees the section's parameters before it:
  `using tx: Tx, clock: Clock = Clock(tx.start)`.

## Calls

A call fills each contextual parameter, in order, from the first of these that answers:

1. **An argument passed by name**, `insert(row, tx = other)`. A contextual parameter is passed
   explicitly only by name; a positional argument never reaches it, and one written for it is an
   error saying to name it.
2. **The given in the nearest scope** whose type conforms to the parameter's (below).
3. **The parameter's default.**

Where none answers, the call is an error. The section takes no part in choosing an overload: the
written arguments choose it, and its contextual parameters are filled afterwards, so a missing given
is an error at the chosen overload, never a reason to choose another. A method with one required
parameter is still [called infix](/spec/operators-and-control-flow/#infix-method-calls), its
section filled the same way.

Filling an argument from a given evaluates nothing: a given is a value already made. The written
arguments are evaluated in the order written; then the section's omitted defaults, in order; then
the other omitted parameters' defaults in parameter order, as before. Every default of an ordinary
parameter sees the parameters before it and the whole section, which is filled first:
`level: Level = logger.defaultLevel` before `using logger: Logger` is legal.

## Resolution and scope

A call looks for a given outward from where it is written, level by level, and stops at the first
level holding one that fits:

1. the enclosing blocks, innermost first, each with the givens declared before the call, where a
   local function's or a lambda's contextual parameters are a level between its body and the block
   it is written in: nearer than that block, and further than the blocks of its body;
2. the contextual parameters of the enclosing function;
3. the contextual parameters of the enclosing class's constructor or actor, for its methods, field
   initializers and `receive`;
4. the givens of the enclosing object's body, for its methods and fields;
5. the module's own top-level givens together with the givens the file imports.

- **A given fits where its type conforms to the parameter's type**, as an argument's must: a given
  `FileLogger` fills `using logger: Logger`, and a given `Logger` does not fill
  `using file: FileLogger`.
- **The nearer level wins outright.** A given in a block hides the module's, whatever their types;
  there is no ranking by how specific a type is.
- **Two givens that fit at one level make the call an error naming both**, and the call passes one
  by name. Within a block or an object this happens only for two different types conforming to the
  parameter's; at the module level, also for a module's given and an imported one.

## Importing givens

**A file sees another module's given only by importing it by name**: `import app.clock.{systemClock}`
brings `systemClock` in as a value and as a given; `import app.clock.systemClock` and an `as` rename
do the same, and so does importing it through a module that [exports](/spec/declarations/#visibility-and-modules)
it. Importing the module whole, `import app.clock`, makes `clock.systemClock` readable as a value
but not a given. There is no wildcard import, of givens either. An import is its file's own: another
file of the module sees the given only by importing it too. A module that exports a given has it as
a given of its own files, as it has every name it exports, and two names that reach one given, by
import or export, are one given. A `private` given cannot be imported.

A given decides, without anything written at the call, which value a function receives, so every
file that relies on one says which in its imports. An extension may be seen through any import of
its module because it can only add a method a call names; a given changes what a call does.

## Lambdas and function values

- **A lambda's body resolves contextual parameters where the lambda is written**, as any name in it
  is resolved, and a given it fills a call with is captured as any value it reads is.
- **A lambda's parameters after `using` are givens in its body**: `db.transaction(using tx ->
  insert(row))`, `(a, using tx: Transaction) -> …`, and as a trailing lambda,
  `db.transaction using tx ->` with its body indented below. Where no
  [contextual function type](#contextual-function-types) is expected they are positional parameters
  of the function value all the same: the lambda's type is `(Transaction) -> unit`, and whoever calls
  it passes the transaction.
- **A function or method taken as a value has its section filled where it is taken**:
  `rows.foreach(insert)` with a given `tx` in scope is `rows.foreach(row -> insert(row))`, the
  transaction captured there. Where none is in scope it is the error a call would be. The value's
  type is the parameters before the section, `(Row) -> unit` for `insert`; a lambda passes the
  section explicitly, `(row, tx) -> insert(row, tx = tx)`. A contextual parameter no given fills
  takes its default at each call of the value, as the lambda would. A method whose parameters are all
  in its section is called with `()`, so `s.current` is its value only where a function type is
  expected. Where a contextual function type with a section as long as its own is expected, the value
  keeps its section instead (below).

## Contextual function types

A function type may end with a `using` section of its own, as a parameter list does: `(using Tx) -> R`
takes a `Tx` from the givens where it is called, `(Row, using Tx) -> unit` a `Row` by position and
then a `Tx`, and `(using Tx, Log) -> R` two. `using` marks every parameter after it, and holds only
types: a function type has no names and no defaults. `@sendable (using Tx) -> R` is one too.

```avin
transaction[R](db: Db, body: (using Tx) -> R) -> R
  given tx = db.begin()
  val result = body()
  tx.commit()
  result

saveAll(db: Db, rows: Vector[Row])
  transaction(db)
    for row in rows do insert(row)
    log("saved ${rows.size}")
```

- **An expression written where a function type whose parameters are all contextual is expected is
  the body of a lambda**, whose contextual parameters are givens in it, at the level of a lambda's
  `using` parameters. The indented block after `transaction(db)` is that body, so is an expression in
  the call's parentheses, `transaction(db, insert(row))`, a declared value's
  (`val job: (using Tx) -> int = count()`) and a `return`'s. A lambda is not one, and checks as
  itself, so `() -> f` at `(using Tx) -> R` is the lambda of no positional parameters, yielding `f`.
  Nor is a name, a member or a type application that is a function value (`body`, `self.handler`,
  `insert`, `s.current`): it is passed as it is, and one of another function type is an error naming
  both types. Any other name is the body: `transaction(db, rows)` yields `rows`. A call is always the
  body, whatever it yields: `transaction(db, makeBody())` yields the function `makeBody()` returns,
  which is passed on instead by naming it, `val body = makeBody()` and then `transaction(db, body)`.
- **A lambda written with only the parameters before the section takes the section's as givens**:
  with `eachRow(db: Db, body: (Row, using Tx) -> unit)`, `eachRow(db) row ->` with its body indented
  below, or `eachRow(db, row -> insert(row))`. A lambda may also write the section's parameters, after
  `using`, to name them: `using tx ->`, `(row, using tx) ->`. A parameter written for a contextual one
  without `using` is an error, and so is a lambda of any other number of parameters.
- **The block is a lambda's body, with a lambda's rules**: `return` leaves it with its value, `?`
  leaves it with the failure, and `break` and `continue` do not leave it. Writing `using tx ->` before
  it or not changes nothing but whether the given has a name.
- **A call of a value of the type fills the section as a call of a function with a `using` section
  does**, from the given in the nearest scope that fits each parameter (above), resolved where the
  call is written. `body()` in `transaction` passes its `tx`. A function type has no defaults, so a
  call no given answers is an error, and so are two givens at the nearest level. The section is passed
  explicitly with `using` before its arguments, all of them in order: `body(using tx)`,
  `each(row, using tx, log)`. `using` before a declared function's arguments is an error: those are
  passed by name, `tx = …`.
- **A function or method taken as a value keeps its section where a contextual function type is
  expected** whose positional parameters and section are as many as its own: with
  `insert(row: Row, using tx: Tx)`, `val f: (Row, using Tx) -> unit = insert` takes the transaction
  at each call of `f`, not where `f` is made. The value's contextual parameters are then held to the
  expected ones as any parameters are, and their defaults are not used: a call of the value has no
  defaults to fall back on.
- **Overloads that take blocks** are chosen by what the block's body needs of its section, by its
  result, and by the types a lambda writes: beside `pick(body: (using A) -> int)` and
  `pick(body: (using B) -> int)`, a block that calls a function `using x: B` reaches the second, and so
  does `(using x: B) -> x.n`. An overload that takes an argument as it is written is chosen before one
  that would make it a block's body: with `value(n: int)` and `value(body: (using A) -> int)`,
  `value(3)` and `value(3 + 4)` call the first, and `value(a())`, where `a` needs an `A` no given is
  for, the second. A lambda's `using` reaches the overload whose parameter is contextual,
  and a parameter written without it one whose parameter is positional. A block each overload takes
  alike makes the call ambiguous.
- **A value of the type is not thrown away.** `rule` written for `rule()` in a block makes nothing run,
  and so does a call that answers a block where a block of no value is expected
  (`server(host, presets())`), so a contextual function value dropped where
  [a `Result` may not be](/spec/errors/#a-result-is-not-dropped) is an error, where any other function
  [is warned of](/spec/errors/#a-function-thrown-away-is-warned-of). `_ = rule` drops one on purpose, and
  `defer rule` is warned of.
- **Modes are part of the type.** `(using Tx) -> R` and `(Tx) -> R` are different types, as `(-> T)`
  and `(T)` are: a value of one is never one of the other, so a function taking a `Tx` by position
  is passed where a contextual one is expected as a lambda, `using tx -> f(tx)`. A contextual
  parameter varies as a positional one does: a `(using Logger) -> R` is a `(using FileLogger) -> R`.
- **Each contextual parameter of a function type is held to the rules of a `using` parameter's type**:
  a type a given may have, naming no type parameter, and not by-name. So `(using int) -> R`,
  `(using Codec[T]) -> R` in a generic function or class and `(using -> Tx) -> R` are errors. The
  result and the positional parameters may name type parameters as any function type's do, so
  `transaction[R](body: (using Tx) -> R) -> R` is generic in what the block yields, and each instance
  resolves the block's calls where the block is written.
- **The type is a function type** for everything else: a given or a contextual parameter is not of
  one, `[T: Ord]` is not met by one, and a value of it is captured, stored and sent as any function
  value is. A lambda made where a `@sendable` contextual function type is expected is held to the
  rules for one; its contextual parameters are its own parameters, not captures, so they are checked
  where the value is called, as an argument is.

## Generic code

A call with a `using` section inside a generic function resolves it where the generic function is
written, once, since the section's type names no type parameter; each instance passes the same
given. The bounds of the generic function's type parameters are untouched by givens, and a bounded
call such as `T.zero` finds its member through the bound, as always. Errors are reported at the
generic definition, not at an instantiation.

## Threads and actors

A given is a lexical value, not a thread's or a task's: nothing carries it across `spawn`, a future
or a message by itself. **A closure that fills a call from a given captures it**, so a `@sendable`
body, a thread's `spawn` and an executor's task are checked for it exactly as for any captured value,
and a given that is not [sendable](/spec/actors/#what-may-be-sent) is an error there naming it. An
actor that needs a context takes it as a `using` parameter of its declaration, filled where the
actor is made and held to the rules of any actor parameter.

## Diagnostics

Each error is at the place a reader would change, and says what to write:

- *no given*: "`insert` needs a `Transaction` for `tx`, and no given of that type is in scope:
  declare one (`given tx = …`), take one as `using tx: Transaction`, import one, or pass `tx = …`". Where a module
  the file imports whole declares one, it adds: "`app.db` declares the given `current`, which this
  file does not import: `import app.db.{current}`". Otherwise it names up to three givens in scope of
  a near type, a supertype of the one needed or one sharing a superclass or a trait of the program's
  with it: "`log` (a `Log`) is in scope, but a `Log` is not a `Tagged`".
- *a given without a name*: "every given has a name, which a call passes it explicitly by and another
  file imports it by: `given logger = Logger(…)`", and where a type stands for the name, "…, and
  `Logger` is a type: `given logger: Logger = …`". The line shown is the one to write. The given
  still fills the calls it was meant for, so none of them is reported for having no given.
- *two givens*: "two givens fit `tx: Transaction` of `insert` here: `primary` (a `PgTransaction`,
  line 4) and `replica` (a `LiteTransaction`, line 5); pass `tx = …`".
- *a second given of one type*: "`replica` is a second given of type `Transaction` in this block,
  beside `primary` (line 4)". The second then fills no call, so a call the first fits is not also
  reported for having two.
- *a function of other modes*: "expected `(using Log) -> unit`, found `(Log) -> unit`; pass
  `using log -> greet(log)`" where `greet` was passed, and the other way "pass
  `log -> greet(using log)`", where the lambda is all the function lacks. A function written as
  anything but a name, as `make()` is, gets one first: "name this function first, as in
  `val f = …`, and pass `using log -> f(log)`". A declared function whose section is wanted by
  position is shown how it is passed: "expected `(Log) -> unit`, but `note` takes `log` after
  `using`; pass `log -> note(log = log)`".
- *positional*: "`tx` is a contextual parameter of `insert`, passed by name: `tx = …`".
- *a type parameter*: "`codec: Codec[T]` names the type parameter `T`, and a contextual
  parameter's type is fixed where its function is declared; take `codec` as an ordinary parameter,
  before the `using`".
- *a built-in type*: "a given is of a class, object, trait or data type: `int` would be given
  wherever an `int` is asked for; give it a type of its own (`data Retries(count: int)`)".
- *no given for a function value*: "this `(using Tx) -> int` needs a `Tx` for its `using` section,
  and no given of that type is in scope: declare one (`given … = …`), take one as `using`, import one,
  or pass one after `using`, as in `(using …)`".
- *a lambda's parameter for a contextual one*: "`tx` stands for the contextual `Tx` of
  `(using Tx) -> int`: write it after `using`, as in `using tx ->`, or leave it out, and the body finds
  the `Tx` as a given". A placeholder's `_` has no name to write there, so it is told "name it after
  `using`, as in `using tx ->`".
- *a block thrown away*: "a `(using Page) -> unit` is discarded here, and never runs; call it with
  `()`, or write `_ = …` to drop it on purpose".
- *`using` at a declared function*: "`using` before an argument passes the contextual parameters of a
  function value; `insert` passes each of its `using` section by name: `tx = …`".

## Why it is sound

Each rule above keeps Avin's nominal typing and its coherent conformances intact; this is the
reason for each.

- **Coherence: a given never competes with an impl.** A trait's implementation for a type is one
  per program, found from the type alone (`impl`, [declarations](/spec/declarations/#impl)), and a
  given cannot replace, shadow or add to it, since no bound ever consults a given. So the classic
  incoherence cannot arise: a `TreeSet[Person]` built in one file orders by `Person`'s `Ord`, and
  code in a file with any givens at all that inserts into it, merges it with another set or searches
  it orders by that same `Ord`; two sets of one type never disagree on their order. Where an order
  other than the natural one is wanted, it is a value the structure is built with and keeps (a
  comparison function passed to `sortWith`, or a key wrapped in `Reverse`, whose type is then a
  different type with its own `Ord`), so the order travels with the value, never with the scope
  that happens to use it.
- **Determinism: one answer per call, decided at compile time.** Resolution is lexical: the levels
  are fixed by where the call is written, the nearest level that fits wins, and two fits at one
  level are an error rather than a choice. No ranking, no import order and no instantiation affects
  it, and a contextual type names no type parameter, so every instance of a generic function
  receives what the one checked definition resolved. The same source always fills the same
  argument.
- **Nominal matching only.** A given fits by conformance, and conformance in Avin is declared: a
  class's superclass and `:` list, a type's impls. A given is never matched by the members it
  happens to have, and a given's type is a nominal type of the program (a class, an object, a trait
  type, a `data` type); the structural types (tuples, function types, unions) and the built-in
  types, which carry no intent of their own, are refused, so no value fills a parameter merely
  because its shape fits.
- **Checked like a written argument.** A filled argument is type-checked exactly as the same
  argument written at the call would be, against the parameter's declared type; a default used in
  its place is checked where it is declared. There is no unchecked path: nothing is cast, nothing
  is looked up by name at run time, and a call that cannot be filled does not compile.
- **No conversions.** A given only ever fills a contextual parameter with a value already of a
  conforming type. It never changes a value's type, never makes a method appear on a type and never
  makes an expression typecheck that would not with the argument written out.
- **No escape from the sharing rules.** A given is a `val` read where the call is written; a closure
  that reads it captures it, and the thread, task and actor checks see that capture as any other. A
  non-sendable given cannot reach another thread through a contextual parameter, and a `var` is
  never a given, so no box is shared by accident.
- **Contextual function types keep every rule above.** A contextual parameter of a function type is
  held to a `using` parameter's types, so it names no type parameter and is nominal; a call of the
  value fills it by the same lexical walk, where the call is written; and the block made at the type
  resolves its own calls where it is written, its section a level of its own between its body and
  the scope around it, so an inner block's `Tx` hides an outer one and nothing of the caller's scope
  leaks in. The block's section is its parameters, passed by the one call that runs it, so a thread,
  task or actor sees a contextual value only as an argument or a capture, which the sharing rules
  check. The mode is part of the type, so no value becomes contextual, or stops being so, by being
  passed.
- **Visible where it acts.** A file sees another module's given only by naming it in its imports, so
  adding a given to a library module cannot change what any existing call in another file
  receives; at worst a newly named import makes a call ambiguous, which is an error, not a silent
  change.

## Cost

**At run time, none.** Every contextual argument is decided by the checker and compiled as a
written argument; a given is a `val`. **At compile time, little and bounded:** each contextual
parameter at a call looks through the levels above, usually a handful, each holding a few givens,
and tests each with the conformance the checker already decides for arguments. Nothing is searched
recursively, no instance is made to find a given, and no choice is retried, since a given has no
type parameters and no contextual parameters of its own to resolve. A value of a contextual function
type is a closure as any function value is, and its section is passed as arguments; a block made at
the type is a lambda, which allocates as one does when it captures, and nothing when it does not. A
name written where such a type is expected is checked once more, with nothing reported, to tell a
function value from a block's body.

## What this does not do

- **No implicit conversions.** A given fills a contextual parameter and nothing else; a value of one
  type never becomes another unasked.
- **No givens that are functions**, built from other givens on demand, and no chains of them: a given
  computed from others is declared with a value that uses them, `given reqLog = log.child(id)`.
- **No generic givens and no givens for bounds** (above).
- **No context that a function value finds by itself**: a value of a
  [contextual function type](#contextual-function-types) receives its section from the call, which
  resolves it where the call is written; a block made at the type sees the givens of the scope it is
  written in and its own section, nothing of the caller's beyond what the call passes.
- **No dynamically scoped context**: what a call receives is decided where it is written.
