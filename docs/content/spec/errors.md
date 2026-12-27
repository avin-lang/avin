---
title: Errors
summary: Recoverable failure is a value; a bug is a trap. No exceptions, no null.
weight: 17
---

Avin uses Sysl's model. There are no exceptions.

**A failure that correct calling code can meet is a value.** A function that can fail returns
`Result[T, E]`, or `Option[T]` when there is no reason to report. The failure is part of the
signature, and the caller must deal with it.

**A bug is a trap.** An index out of bounds, division by zero, an invalid conversion, `next()` on an
exhausted iterator or a failed assertion stops the program with a message and the source location.
A trap is not a value and cannot be caught. What the program needs put back as it ends, a
terminal's mode, goes in an [exit hook](/spec/system-library/#exit-hooks), which runs after the
trap's report, for every trap but running out of stack.

**`fail(message)` is how a program says "this cannot happen".** It is in the prelude, stops the
program with `message` at the place it is called, and has type `Nothing`, so it stands where a value
of any type is expected:

```avin
val n: int = if ok then 1 else fail("no") // traps with `no`, at main.avin:2:36
```

What a function needs of its arguments is a [`require` clause](/spec/contracts/) at the head of its
body, and what it promises an `ensure` clause. A broken one is the caller's bug or the function's,
so it traps: `requirement failed` or `guarantee failed`, then the clause's message, which is built
only when the clause fails, or the condition as written, with the values it compared. A failed
precondition is reported at the clause and at the call that broke it, a failed postcondition at the
clause and at the way out it was broken on. `assert` (see [tests](/spec/declarations/#tests)) states what the program itself
guarantees as it goes; a contract states what a caller owes and what it is owed.

**`todo()`** and **`todo(message)`** stand for code not yet written. They have type `Nothing`, as
`fail` has, so a branch of any type may be one; reached, they trap with `not implemented`, or
`not implemented: ` and the message.

```avin
half(n: int) -> int
  require n rem 2 == 0, s"$n is even"
  n / 2

half(3) // `requirement failed: 3 is even`, at main.avin:2:11, called at main.avin:5:1

area(s: Shape) -> real = s match
  Circle(r) -> r * r * 3.14159
  Polygon(_) -> todo("polygons") // `not implemented: polygons`, at main.avin:9:17
```

**The location is in the program's own code.** A trap reached inside the core library, whether the
library asked for it, as `m(k)` on a missing key does, or a check failed there, such as an overflow,
reports the place where the program last called into the library, with the library's reason:

```avin
main()
  val b = Buffer[int]()
  b.remove(0) // traps with `index out of range`, at main.avin:3:3
```

That holds however deep in the library the trap is, and whether the program called the library
directly, through a trait or through a function value. When the library calls back into the
program, as `Array.tabulate` calls the function it is given, a trap the program's code reaches in
the library again reports that inner call, the nearest one the program wrote.

**Running out of stack is a trap.** Recursion that never reaches a base case stops the program with
`avin: trap: stack overflow`, after the output it had already written. Under it the report names the function the thread was in, without its place, and no exit hook runs: the
report comes from a handler on a stack of its own, where no Avin code can run.

```text
avin: trap: stack overflow
  in Tree.depth
```

The name is read from the program's own symbols, as a [profile](/getting-started/profiling/#what-a-row-is)
shows it, after its module where it has one: `lambda in main`, `geometry.area`. Where the stack ran out
inside the runtime, it is that of the function that called it, which may be one of the standard library's. In
functions that call each other it is the one that was running, any of them. A program whose symbols were
stripped, or a stack that ran out where the caller cannot be told, has no such line.
It holds on the main thread, whose stack is the operating system's to size, and on every thread
`spawn` starts, whose stack is 8 MiB unless `spawn` is asked for another size.

## A trap's report

The report goes to standard error: `avin: trap: ` and the reason, then the place on a line of its
own. A trap in an actor names the actor, and a broken [contract](/spec/contracts/#a-violation) names
a second place:

```text
avin: trap: integer overflow
  at gcd.avin:12:9

avin: trap in Counter#3: stopping Worker#7, which is not one of this actor's
                         children: an actor that should end on request is sent
                         a message saying so
  at counter.avin:9:10

avin: trap: requirement failed: `n >= 0`; `n` was -3
  at main.avin:2:11
  called at main.avin:9:3
```

A trap in the code of a contract clause [says which clause](/spec/contracts/#a-trap-in-a-clause) was being
checked.

A reason wider than 76 columns is wrapped at spaces, as a compile-time message is, each later line
under the reason's first character and no backquoted span broken. A line break in the reason itself
is kept. A place is never broken, whatever its width.

**No character of a report moves the terminal it is read in.** A reason, or an actor's name, may hold
text from outside the program, so these characters are written as a string literal writes them, `\r`,
`\0`, `\u{1b}`, `\u{202e}`:

- every control character (`char.isControl`) but the line break and the tab, which stay as they are;
- the line and paragraph separators, U+2028 and U+2029;
- the controls of text direction, U+061C, U+200E, U+200F, U+202A to U+202E and U+2066 to U+2069.

```text
fail("no route for /\u{1b}[2J\r") // avin: trap: no route for /\u{1b}[2J\r
```

Every other character, a backslash among them, is written as it is, and a line's width is that of the
text written. Only the report changes: an actor's `Failed` reason and the text a test's `should_trap`
names are the reason as the program gave it. The same holds for what the
[deadlock report](/spec/threads/#diagnostics) and an actor's restart say, for the error
[`main`](/spec/declarations/#main) answers, and for the `report` of a
[command-line mistake](/spec/system-library/#avincli). A program that wants color in
its errors prints them itself.

## The ? operator

`expr?` unwraps `Ok(v)` or `Some(v)` to `v`. On `Err(e)` or `None` it returns from the enclosing
function immediately. On a `Result`, the error is converted through `From` when the caller's error
type differs:

```avin
data ConfigError
  Unreadable(cause: IoError)
  Malformed(cause: ParseError)
  Invalid(key: string)

impl From[IoError] for ConfigError
  static from(value: IoError) -> ConfigError = Unreadable(value)

impl From[ParseError] for ConfigError
  static from(value: ParseError) -> ConfigError = Malformed(value)

loadConfig(path: string) -> Result[Config, ConfigError]
  val text = readText(path)?
  val doc = parseDocument(text)?
  configOf(doc)
```

`From[E]` is a core trait with one static member, `static from(value: E) -> Self`, so an error type
implements it once for each error it wraps. On `Err(e)`, with `e` of type `E` and the enclosing
function yielding errors of `F`:

- **Where `E` is an `F`**, `e` is passed on unchanged.
- **Otherwise `F.from(e)`** makes the error passed on, through `F`'s conformance to `From[E]`. Where
  `F` has none, a conformance `From[X]` with `E` an `X` serves, if exactly one is more specific
  than every other: an error of a subclass converts through its superclass's.
- **No conformance is an error** naming the one missing, `From[E]`; several equally specific are an
  error naming them. An impl belongs in the module of its type, so one can be written only where the
  program declares `F`. For an `F` of the library or a built-in type, such as `string`, the ways on
  are the union `F | E` below and converting the error first, `r.mapErr(e -> …)?`.
- **A union of errors needs no wrapper type.** "`E` is an `F`" includes `E` being a member of a
  union `F`, or a union whose members are all members of `F`; where `F` is a union, the one member
  implementing `From[E]` converts it; where `E` is a union and `F` is not, each member converts on
  its own. So `load(path) -> Result[Config, IoError | ParseError]` may `?` a `Result[_, IoError]` and a
  `Result[_, ParseError]`. The full rule is in [union types](/spec/unions/#errors-and-).
- **A type parameter converts through its bounds**: in
  `load[F: From[IoError] & From[ParseError]](path: string) -> Result[Doc, F]`, both errors convert,
  and each instance calls its type argument's `from`.

**The type expected of `expr?` is expected of the value in `expr`**, so a literal, a lambda or a type
argument inside takes its type from there, as it does where `expr` is written with its own type. With
`keep[T](value: T) -> Result[T, string]` and `type Method = "GET" | "POST"`:

```avin
val method: Method = keep("GET")?
val sizes: Vector[long] = keep([1, 2])?
val width: (string) -> int = keep(s -> s.charCount)?
```

`expr` is checked by itself first, and against the expected type only where that fails or gives a
value of another type. So a `Dog` read by `?` where an `Animal` is expected is still made as a
`Dog`, and then used as an `Animal`. The error type is left out, since `?` may convert an error on its
way out. Only an `expr` whose errors have no way out of the enclosing function is checked against
that function's error type: `ensure(n > 0, "low")?` in a function whose errors are `"low" | "high"`.

An `Option` `?` cannot exit a function returning `Result`, and the enclosing function's result type
must be able to carry the failure. `main` may answer with `Result[unit, E]` or `Result[int, E]`,
so a whole program can use `?`: an `Err` reaching the end of `main` is written to standard error as
`error: ` and its `Display`, and the program exits with 1 (see [`main`](/spec/declarations/#main)).

`?` returns from the function it is written in; inside a lambda, from the lambda. That function's
result type must be declared, or for a lambda known where it is written, as in
`val f: (string) -> Option[int] = s -> Some(parse(s)? + 1)`, or by a type written on its body, as in
`lines.map(s -> (Some(parse(s)? + 1): Option[int]))`. For a lambda, known in shape is
enough: where the function expected yields an `Option`, or a `Result` whose error type is known,
and the value's type is still to be inferred, as in a generic
`transaction[T](f: (Tx) -> Result[T, DbError]) -> Result[T, DbError]`, `?` checks against that
shape and the body decides the value's type, so `db.transaction(tx -> Ok(tx.execute(sql)? + 1))`
takes `T = int`. `return` in such a lambda checks against the same shape. A `Result` whose error
type is itself still unknown, and a result of any other shape, are not enough: the call's type
arguments, written, then give them, as in `db.transaction[Booking, Refusal](tx -> …)`. So
`prices.map(p -> p.toIntResult?)` is an error, since `map` takes a function of any result: to stop
at the first failure, `prices.traverse(p -> p.toIntResult)` maps with a function yielding the
`Result` itself and gives one `Result` of all the values. A delayed argument
and a class body cannot be left by `?`, as they cannot by `return`.

## A Result is not dropped

**A `Result` whose value is thrown away is an error**, so a failure cannot pass unseen. A `Future`
is held to the same rule, since dropping one leaves its computation's answer, a `Result` as often as
not, with nobody to read it. A value is thrown away where it is:

- a statement of a block, other than the value the block yields;
- the last line of a function that yields `unit`, or of a lambda whose function type yields `unit`,
  as in `xs.foreach(x -> fs.remove(x))`;
- a branch of an `if` without `else`, or of an `if` or `match` written as a statement;
- the body of a loop.

```avin
save(text: string)
  fs.writeText("out.txt", text) // error: a `Result` is discarded here
```

**A `Thread` whose body answers a `Result` or a `Future` is held to the same rule**, since the answer
goes with it: `spawn(() -> fs.writeText("out.txt", text))` as a statement is an error. Join the thread
and handle what it answers, or write `_ = spawn(…)`. A thread that answers anything else is started
and left freely, one answering an `Option` among them, as an `Option` itself is dropped freely.

**A value of a [contextual function type](/spec/contextual-parameters/#contextual-function-types) is
held to it too**, since it is a block that was made and never ran: `rule` as a statement is an error
where `rule()` was meant. Any other function is [warned of](#a-function-thrown-away-is-warned-of).

A failure is handled with `?`, a `match`, or one of `Result`'s methods (`getOrElse`, `isOk`, …).
**`_ = e` drops a value on purpose**: it evaluates `e` and keeps nothing, which says to a reader that
the failure was considered and does not matter, as with a socket closed after its answer was read:

```avin
_ = fs.remove(scratch)
if closed then _ = conn.close() else _ = conn.held()
```

**A deferred statement may drop its `Result`**: `defer f.close()` runs while its block is being left,
where no `?` or `return` could pass a failure on. A lambda written inside one is a function of its
own and follows the rule. Values of every other type are dropped freely, a function with a warning
(below): a statement such as `buffer.append(x)` that answers the buffer needs no `_ =`.

### A `Result` kept and never read is warned of

A `val` that holds a `Result` no code reads hides a failure as a dropped one does, so **it is warned
of**, at the `val`:

```avin
save(text: string)
  val saved = fs.writeText("out.txt", text) // warning: `saved` holds a `Result` that is never read
  println("saved")
```

Reading it anywhere, a lambda included, is enough; `_ = e` drops it on purpose. `val _ = e` says as
much, as does a name that begins with `_`, and neither is warned of. A value entered in `avin repl`,
named or not, isn't either: it has been shown, and a later input may read it.

### A function thrown away is warned of

A function value thrown away is nearly always a call whose parentheses were forgotten, so **it
is warned of in each of the places above**, and in a deferred statement and an argument
[passed by name](/spec/by-name/) whose parameter yields `unit`, since `defer close` closes nothing:

```avin
add() = println("added")

button(label: string, act: () -> unit) = act()

main()
  button("Add one", () -> add) // warning: `add` is named here but not called
  button("Add one", () -> add()) // calls it at each press
  button("Add one", add) // so does passing the function itself
```

The warning is at the function, and says how to call it and how to drop it on purpose:

| Thrown away | Warning |
|---|---|
| a function that takes nothing, by name | `` `add` is named here but not called, so it does nothing; write `add()` to call it, or `_ = add` to drop it on purpose `` |
| one that takes parameters | `` `d.save` is named here but not called, so it does nothing; write `d.save(…)` with the `string` it takes, or `_ = d.save` to drop it on purpose `` |
| what a call answers | `` the function `maker()` answers is not called, so it does nothing; write `maker()()` to call it, or `_ = maker()` to drop it on purpose `` |
| a lambda | `` this lambda is not called, so its body never runs; write its body alone, or `_ = …` to drop it on purpose `` |

Where the body of a lambda or a function yielding `unit` is an `if` or a `match`, each branch and arm
that gives a function is warned of. **`_ = add` says it is on purpose and is silent.** So is a method
declared with no parameter list, which its name alone calls; a lambda whose result is a type
parameter or a function type, which yields the function; and a value that only holds a function, such
as an `Option`, a tuple or a union. A warning
[never fails a build](/spec/strings-and-formatting/#a-hole-in-a-plain-literal-is-warned-of).

### A test every value passes is warned of

`e is x`, whose pattern is a new name, is true of every value, and gets a warning where nothing reads
`x`, as `e is _` does. A name spelled as a variant is, with a capital, and in no scope is an error
instead: a variant whose import was forgotten never matches everything. [Names that
bind](/spec/operators-and-control-flow/#names-that-bind) has both rules.

## The Error trait

An error meant for a person to read is an `Error`, a core trait in the prelude:

```avin
trait Error: Display
  message -> string
  cause -> Option[Error] = None
  override display(out: Writer, spec: FormatSpec) // message, then ": " and the cause
```

- **`message` is the error's own sentence**, without its cause's; `cause` is the failure that led to
  it, `None` by default. Both are [parameterless](/spec/declarations/#parameterless-methods): they
  read what the error holds, so `e.message` and `e.cause` take no parentheses. A data type's field
  named `message` implements the first.
- **An error shows as its whole chain.** The display is the message, then `: ` and the cause as
  it shows, so each level adds its sentence in front: `loading config: cannot read app.conf: no such
  file or directory`. A message that is empty is left out with its `: `. A data type implementing
  `Error` takes this display in place of the one it would have by its fields; one with a `Display`
  of its own keeps it, and its cause, if any, is then its own to show.
- **Every error type of the standard library is an `Error`**, as the json package's `JsonError`
  is. By module they are:

  | Module | Error types |
  |---|---|
  | the prelude | `ContextError`, `NumberError`, `Utf8Error` |
  | `avin.actors` | `AskError`, `SendError` |
  | `avin.binary`, `avin.cbor`, `avin.msgpack`, `avin.toml` | `BinaryError`, `CborError`, `MsgpackError`, `TomlError` |
  | `avin.c` | `Errno` |
  | `avin.cli` | `ArgsError` |
  | `avin.compress` | `CompressError` |
  | `avin.crypto` | `CryptoError`, `OtpError`; `PasswordHashError` in `avin.crypto.password`, `X509Error` in `avin.crypto.x509` |
  | `avin.encoding` | `DecodeError` |
  | `avin.io` | `IoError` |
  | `avin.net` | `UrlError` |
  | `avin.net.http` | `HttpError`, `WebSocketError`, `CookieError`, `FormError`, `ParamError` |
  | `avin.net.idna` | `IdnaError`, `PunycodeError` |
  | `avin.net.mail`, `avin.net.smtp` | `MailError`, `SmtpError` |
  | `avin.net.redis` | `RedisError`, `RespError` |
  | `avin.net.tls` | `TlsError` |
  | `avin.process` | `CommandError` |
  | `avin.regex` | `PatternError`, `MatchError` |
  | `avin.resilience`, `avin.threads` | `BreakerError[E]` and `PoolError[E]`, where `E` is an `Error`; `DeadlineExceeded` |
  | `avin.sqlite` | `SqliteError` |
  | `avin.time` | `TimeParseError`, `ZoneError`, `ZoneTimeError` |

  An error that only wraps another one, as `CommandError.Io(e)` does, has `e`'s message and no
  cause of its own, so it shows once.
- **A type of the program's own becomes one** by giving it a message:

```avin
data ParseError(line: int, text: string)

impl Error for ParseError
  message -> string = s"line $line: cannot read \"$text\""
```

**`context` puts an error in context.** On a `Result[T, E]` whose `E` is an `Error`,
`context(text)` keeps an `Ok` and wraps an `Err(e)` as `Err(ContextError(text, e))`, an error whose
message is `text` and whose cause is `e`. The text is passed [by name](/spec/by-name/), so it is
built only for an `Err`. Contexts nest, the outermost first when shown:

```avin
loadConfig(path: string) -> Result[Config, ContextError]
  val text = fs.readText(path).context(s"loading $path")?
  parseConfig(text).context("reading the settings")
// Err(loading app.conf: cannot read app.conf: no such file or directory)
```

`ContextError(message: string, inner: Error)` is a data type of the prelude; a program reaches the
error it wraps by `inner`, or through `cause`, and takes it apart by a type pattern, `io: IoError`
in a `match` arm or `e.inner is _: IoError`, since its static type is the trait.
`context` takes any error that is an `Error`: a type parameter bounded by `Error`, and a
[union](/spec/unions/) of error types each of which is one, so `load(path).context("loading")` works
on a `Result[Config, IoError | ParseError]`. And `Error` is a type like any trait: a function
answering `Result[T, Error]` can `?` every error type, each passed on unchanged, which is what a
`main` that answers a `Result` wants.

## Option and Result

Both are `data` types of the core library, written in Avin:

```avin
data Option[+T]
  Some(value: T)
  None

data Result[+T, +E]
  Ok(value: T)
  Err(error: E)
```

Their methods:

| `Option[T]` | `Result[T, E]` |
|---|---|
| `isDefined`, `isEmpty` | `isOk`, `isErr` |
| `getOrElse[B >: T](default: -> B) -> B` | `getOrElse[U >: T](default: -> U) -> U` |
| `orElse[B >: T](other: -> Option[B]) -> Option[B]` | `ok -> Option[T]`, `err -> Option[E]`; `toOption -> Option[T]`, the same as `ok` |
| `map[U](f: (T) -> U) -> Option[U]` | `map[U](f: (T) -> U) -> Result[U, E]` |
| `flatMap[U](f: (T) -> Option[U]) -> Option[U]` | `mapErr[F](f: (E) -> F) -> Result[T, F]` |
| `filter(p: (T) -> bool) -> Option[T]` | `flatMap[U, F >: E](f: (T) -> Result[U, F]) -> Result[U, F]` |
| `fold[U](ifNone: -> U, f: (T) -> U) -> U` | `fold[U](onErr: (E) -> U, onOk: (T) -> U) -> U` |
| `foreach(f: (T) -> unit)` | `foreach(f: (T) -> unit)` |
| `exists(p: (T) -> bool) -> bool` | `exists(p: (T) -> bool) -> bool` |
| `forall(p: (T) -> bool) -> bool` | `forall(p: (T) -> bool) -> bool` |
| `contains[T1 >: T](x: T1) -> bool` | `orElse[U >: T, F](f: (E) -> Result[U, F]) -> Result[U, F]` |
| `toList -> List[T]`, `toVector -> Vector[T]` | `toList -> List[T]` |
| `zip[T1 >: T, U](other: Option[U]) -> Option[(T1, U)]` | |
| `get -> T`, trapping on `None` | `get -> T`, trapping on `Err` |
| `filterNot(p: (T) -> bool) -> Option[T]` | |

An `Option` also has `toRight[L](left: -> L) -> Either[L, T]` and `toLeft[R](right: -> R) ->
Either[T, R]`, which put its value on one side of an [`Either`](#either) and the argument, evaluated
only for `None`, on the other. It also has `okOr[E](error: E) -> Result[T, E]` and
`okOrElse[E](f: () -> E) -> Result[T, E]`, giving `Ok` of the value or `Err` of the error, which
`okOrElse` calls only for `None` (`Result`'s `ok` and `err` go the other way). It also has `iterator()` (one element or none) and `knownSize` (1 or 0), and a second `flatMap` taking a function that answers a collection, which answers a `Vector` (empty for `None`); every collection's `flatMap` takes a function answering an option, so `xs.flatMap(_.toIntOption)` keeps the numbers and a `for` comprehension draws from options and collections alike ([collections](/spec/collections/#operations-without-higher-kinded-types)). An
`Option[(A, B)]` has `unzip` giving the two options, an `Option[Option[T]]` also has `flatten`, and an `Option` has `nonEmpty` beside `isDefined` and
`isEmpty`. There is no `orNull`, since Avin has no null.

**`get` is for a value that must be there**: a test, a script, or a case the program has already
ruled out. Where there is none it stops the program at the place of the call, with the trap
`get of None` for an `Option`, and for a `Result` one that shows the error:

```text
main()
  println(fs.readText("port.txt").get)
// avin: trap: get of Err: cannot read port.txt: no such file or directory
//   at main.avin:4:11
```

The error is shown as [`println` shows it](/spec/strings-and-formatting/#rendering): by its
`Display`, on as many lines as that takes, and by its type's name where it has none. A trap in that
`Display` is the one reported. An `Ok` shows nothing, whatever its error type. Each `get` of a nested
`Result` stands for one level, so `r.get` on a `Result[Result[T, E], F]` is a `Result[T, E]`, and a
statement may not [drop](#a-result-is-not-dropped) it. A failure the program should survive is
handled with `?`, a `match` or `getOrElse` instead.

The companion makes an option from a condition: `Option.when(condition, value)` is `Some(value)`
where `condition` holds and `None` where it does not, and `Option.unless(condition, value)` the other
way round. The value is passed by name, so it is evaluated only for `Some`, and once:
`Option.when(n > 0, expensive(n))` calls `expensive` only for a positive `n`.

An `Option[T]` is an `Ord` when `T` is: `None` orders before every `Some`, and two `Some`s order as
their values. So `derives Ord` works on a data type with an `Option` field, a `Vector[Option[int]]`
sorts and has a `max` and `min`, and `None < Some(0)`. The order nests (`None`, `Some(None)`,
`Some(Some(1))`), and an option of a type without `Ord` has none.

`exists` is false and `forall` true for `None` and for `Err`, which hold no value. `toList` and
`toVector` give one element or none.

A default or an alternative is passed by name, so it is evaluated only when it is used. A method
that takes in a value which may be wider than the one held takes it as a type with `T` (or `E`) as
its [lower bound](/spec/generics/#lower-bounds), and the result widens to it: on an `Option[Cat]`,
`getOrElse(dog)` is an `Animal`, `orElse(Some(dog))` an `Option[Animal]`, and `contains(animal)`
compares the cat with an `Animal`. On an `Option[int]` the bound admits only `int`. A type that
shares nothing with the one held is an error rather than an `Any`: `r.flatMap(f)` on a
`Result[int, NumberError]`, with an `f` whose errors are strings, is refused. To keep either error,
declare the union, `val q: Result[int, string | NumberError] = r.flatMap(f)`, or make the two agree
first with `mapErr`.

`None` with nothing to settle its type is an `Option[Nothing]`, and `Ok(1)` a `Result[int,
Nothing]` (see [inference](/spec/generics/#inference)). No value has type `Nothing`, so either is an
instance of any `Option` or `Result` with the other arguments: a module's `val none = None` is an
`Option[int]` where one is wanted.

## Either

`Either` holds a value of one of two types. It is a `data` type of the core library, written in Avin,
covariant in both sides:

```avin
data Either[+L, +R]
  Left(value: L)
  Right(value: R)
```

`Result` is the type for something that can fail, and it is what `?` takes apart; `Either` is the
plain choice of two, with no `?` and no `From`. Its methods are right-biased: those that look at a
value look at a `Right`'s and pass a `Left` through unchanged, so a `Left` is where a reason goes.

| Method | On a `Right(b)` | On a `Left(a)` |
|---|---|---|
| `isLeft`, `isRight` | false, true | true, false |
| `fold[C](fa: (L) -> C, fb: (R) -> C) -> C` | `fb(b)` | `fa(a)` |
| `swap -> Either[R, L]` | `Left(b)` | `Right(a)` |
| `map[R2](f: (R) -> R2) -> Either[L, R2]` | `Right(f(b))` | itself |
| `flatMap[L1 >: L, R2](f: (R) -> Either[L1, R2]) -> Either[L1, R2]` | `f(b)` | itself |
| `getOrElse[R1 >: R](default: -> R1) -> R1` | `b` | `default` |
| `orElse[L1 >: L, R1 >: R](other: -> Either[L1, R1]) -> Either[L1, R1]` | itself | `other` |
| `contains[R1 >: R](x: R1) -> bool` | `b == x` | false |
| `exists(p: (R) -> bool) -> bool` | `p(b)` | false |
| `forall(p: (R) -> bool) -> bool` | `p(b)` | true |
| `filterOrElse[L1 >: L](p: (R) -> bool, zero: -> L1) -> Either[L1, R]` | itself if `p(b)`, else `Left(zero)` | itself |
| `toOption -> Option[R]` | `Some(b)` | `None` |
| `toList -> List[R]`, `toVector -> Vector[R]` | one element | empty |
| `foreach(f: (R) -> unit)` | calls `f(b)` | nothing |
| `iterator() -> Iterator[R]` | one element | empty |

Some methods are for an `Either` of a particular shape, added by an `impl` on it as `Option`'s
`flatten` is:

- `merge` on an `Either[A, A]` gives the value from whichever side holds it.
- `joinLeft` on an `Either[Either[C, R], R]` gives the inner either of a `Left`, and keeps a `Right`.
- `joinRight` on an `Either[L, Either[L, C]]` gives the inner either of a `Right`, and keeps a `Left`.

`Either.cond[L, R](test: bool, right: -> R, left: -> L) -> Either[L, R]` is `Right(right)` when
`test` holds and `Left(left)` otherwise, evaluating only the side it uses. Defaults and alternatives
are passed by name, and a value taken in may be wider than its side, through a lower bound, as for
`Option`: on an `Either[string, Cat]`, `getOrElse(dog)` is an `Animal`. `Left(1)` with nothing to
settle its right side is an `Either[int, Nothing]`, an instance of any `Either[int, R]`.

A `match` covers an `Either` with a `Left` and a `Right` arm that each cover their value. Eithers are
equal, hash and show by side and value: `Right(4)`, `Left(no)`, and under `debug` `Left("no")`.
There is no left projection: `swap` turns the left side into the one the methods work on.

An `Either[L, R]` is an `Ord` when `L` and `R` are: every `Left` orders before every `Right`, and two
on the same side order as their values. A `Result[T, E]` is ordered the same way with `Err` in the
place of `Left` and `Ok` in the place of `Right`: every `Err` before every `Ok`, so a failure sorts
before a success exactly as a `Left` sorts before a `Right`. Both sort, have `max` and `min`, key a
`TreeMap` or `TreeSet`, and may be a field of a type that `derives Ord`; they nest with `Option` and
tuples, and one with a part of a type that has no `Ord` has none.

## Not in Avin

`throw`, `try`/`catch`/`finally`, `Try`, checked or unchecked exceptions, and `null`. A resource is
given back on every path, the early `return`s and `?`s included, by a
[`defer`](/spec/operators-and-control-flow/#defer) written beside the code that took it.
