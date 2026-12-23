---
title: Compile-time metaprogramming
summary: A proposal, not built — constants evaluated while compiling, contracts checked on arguments the compiler already knows, checks and tables in derive templates, inline functions with constant parameters, and typed code built by a function; what each stage solves, its limits, and what is refused.
weight: 25
---

**This chapter is a proposal. None of it is built**, and the forms on this page are written in
`text` fences for that reason. What Avin does today is in [derivation](/spec/derivation/),
[contracts](/spec/contracts/) and the other chapters.

The proposal in one paragraph: the compiler gains an **evaluator**, an interpreter for ordinary Avin
with no way to reach anything outside the program. Five uses are made of it, each a stage that is
worth having if the next is never built. Every stage checks types first and evaluates second, so no
program text is produced and no type depends on what an evaluation answers.

| Stage | What is written | What it is for |
| --- | --- | --- |
| [1. Constants](#constants) | `const val table: Vector[int] = …` | Tables and settings computed while compiling, and named bounds |
| [2. Contracts on what is known](#contracts-on-what-is-known) | nothing new, and `const require` | A mistake in a literal reported by `avin check` rather than by a run |
| [3. Derivations that check and precompute](#derivations-that-check-and-precompute) | `const require` and `static const val` in a template | A misused annotation reported at the type, and tables made per type |
| [4. Inline functions](#inline-functions) | `inline f(const pattern: string)` | One constant per call, such as a compiled pattern |
| [5. Code that builds code](#code-that-builds-code) | `inline f(c: Code[bool]) -> Code[unit]` | A library that needs the expression as well as its value |

## What it must solve

The problems were looked for in the Avin that exists: the standard library, the JSON, PostgreSQL,
YAML, configuration and SIFT packages, the fettle configuration tool, the marshal job manager and the
turbine server framework.

| Problem | Where it is met | What solves it |
| --- | --- | --- |
| A codec, a row reader or a query reader for each type | Ten templates in the packages above (JSON, YAML, SIFT, PostgreSQL rows, configuration, turbine's `Query` and `RouteData`) and seven more in the standard library's formats and SQLite | **Derivation, today** |
| A description of a type: a JSON schema, a route's parameters | the JSON package's schemas, turbine's `parameters()` | **Derivation, today** (`walkShape`, `typeOf`) |
| A literal that is wrong: a pattern, a markup template, a date's pattern | `Regex("(ab")` and `` html"<p class=$name>" `` pass `avin check` and trap when the line runs | Stage 2 |
| A number of arguments that does not match a text | `query("… $1 … $2", x)` in the PostgreSQL package; the server reports it | Stage 2 |
| A misused annotation | `@JsonOmit` on a field with nothing to decode it by fails when a value is decoded; two fields given one `@JsonKey` are accepted, and the second is never read | Stage 3 |
| Problems a template finds in a type | turbine's `RouteData.problems()`, a list made while the server starts | Stage 3 |
| A table computed as the program starts, or on first use | SIFT's 256 byte classes, the JSON decoder's key tables | Stages 1 and 3 |
| A bound or a limit with a name | `type Row = int within 0..limit` is refused, since only literals are constants | Stage 1 |
| Work repeated at every use of a literal | a `Regex` made inside a function, a `BigDecimal` literal's text, an `html` template read again each time it renders | Stage 4 |
| An assertion that can say only that it failed | `assert(a > 4)` reports `assertion failed`, with neither the condition nor the values | Stage 5 |
| One declaration for each number of parameters | turbine writes 28 typed overloads (seven verbs by zero to three inputs), twice | Not this chapter: see [what is refused](#what-is-refused) |
| Code made from files outside the program | the Unicode tables of the standard library, written by four scripts from the Unicode database | Stays a script: see [what is refused](#what-is-refused) |

Two things follow. **Derivation already covers what is most often asked of metaprogramming**, code
for each field of a type, and nothing here replaces it. And **most of what is left is checking, not
generating**: a library that knows a literal is wrong has no way to say so before the program runs.
That is why contracts come second and code that builds code comes last.

## Constants

A `const val` is a value the compiler evaluates:

```text
const val limit: int = 50
type Row = int within 0..<limit

private classOf(b: int) -> int = …
private const val byteClasses: ArraySeq[int] = ArraySeq.tabulate(256, classOf)
```

`const val` stands where a `val` does: at a module's top level, among an `object`'s or a type's
`static` members, and in a function's body. `const` is a word only directly before `val`, `require`
and a parameter's name; elsewhere it is a name like any other.

- **The initializer is ordinary Avin.** It calls any function, uses `var`s and loops, makes and
  changes objects of its own and matches on what they are. It is checked as any `val`'s initializer
  is, then evaluated, and the program holds the answer as read-only data. Nothing runs before `main`
  to make it.
- **Its meaning is the run-time meaning.** Overflow traps, a real is the 64-bit real of the target,
  a map has the order it has at run time, and `avin.target` names the machine the program is built
  for, not the one building it.
- **It reads only what is known**: literals, other `const val`s, and `val`s the compiler already
  makes itself, such as `package.version`. Reading any other module-level `val`, a `var`, a parameter
  or a local is an error naming it. Constants reading one another in a cycle are an error naming the
  cycle.
- **It must finish with a value.** A trap, a thread, a message, a clock, a random number, input,
  output, or a `@sysl` or `@c` binding stops it with an error at the constant
  ([limits](#limits)). The core library's own bindings that only compute, such as a character's
  properties and the text of a real, are answered by the compiler, which has the same functions.
- **A plain `val` is unchanged.** It is still computed as the program starts, unless it is built only
  of literals. Whether a value is computed while compiling is written in the program, so an error or a
  slower build has a line to point at.

**What a constant may hold**: numbers, `bool`, `char`, `string`, `unit`, tuples, `data` values, `object`s,
`Vector`s and `ArraySeq`s of any length, the other immutable collections, and an object of a class
where neither it nor anything it holds has a `var` or a `lazy val`. An object with an identity is one
object, the same each time the constant is read. An `Array` and every other mutable object is
refused, naming the path to it: every reader would share it, and its storage could come to refer to
the heap from data the collector does not scan. An opened file, a lock, a handle and a function value
are refused as well, and so is hashing an object that hashes by its identity, whose hash is not known
until the program runs.

**In a type.** A bound of `within` may name a `const val` whose own initializer is made of what a
bound may say: literals, arithmetic, `MinValue` and `MaxValue`, and other such constants. A call is
refused there, so the types of a program are still known before anything is evaluated.

**In generic code** a `const val` may use a type parameter's static members. It is then evaluated
once for each instance the program makes, as `T.MaxValue` is folded for each.

## Contracts on what is known

A [`require`](/spec/contracts/#preconditions-and-postconditions) says what a call must establish.
Where the compiler knows the arguments, it evaluates the clause, and a call that is certain to break
it is an error:

```text
half(n: int) -> int
  require n >= 0, s"half of a negative number, $n"
  n / 2

half(-1)
```

```text
error: requirement failed: half of a negative number, -1
 --> main.avin:5:6
  |
5 | half(-1)
  |      ^^
  = the clause is at main.avin:2:11
```

- **An argument is known** when it is a literal, a `const val`, or built of known values by an
  operator, a tuple, a `data` constructor, a collection literal or an `s"…"`. A call in an argument
  is not evaluated, so what a call costs the build stays visible: name the result as a `const val`.
- **A clause may be decided with only some arguments known.** The evaluator carries an unknown value
  as unknown and gives up only where the answer needs it. A repeated parameter has a known length
  whatever its values are, so a clause may compare the placeholders of a known text with
  `params.length`.
- **Undecided means what it means today.** The clause is checked when the call runs. Nothing is
  removed but a check shown to hold, as [contracts](/spec/contracts/#cost) promises.
- **`where` predicates and a data type's invariants are decided the same way**: with `type Even = int
  where self rem 2 == 0`, `val e: Even = 7` becomes an error.
- **A test that expects the trap keeps it.** In a function marked `@test(should_trap: …)` a clause
  known to fail is left for the run.

### `const require`

A precondition is also a promise to stop at run time, which a library may not want: the function may
answer an `Err`, or have a better message of its own. A **`const require`** is checked only while
compiling:

```text
query(sql: string, params: ToPg*) -> Result[Vector[Row], PgError]
  const require placeholders(sql) == params.length,
    s"the statement has ${placeholders(sql)} parameters and is given ${params.length}"
  …
```

Where the clause cannot be decided it says nothing and costs nothing: no code is made for it. It is
not part of what a caller may rely on or a proof may use. A clause that runs out of its
[limit](#limits) is a warning at the call, since no later check stands behind it.

The rule for a library author is short: use `require` where the program should stop on a bad value,
and `const require` to report early what the function already handles.

## Derivations that check and precompute

A [derive template](/spec/derivation/#derive-templates) gains two members, both evaluated for each
deriving type:

- **`const require condition, message`** at the head of the template refuses a type. It may use
  `T.shape()`, `T.typeOf()`, and `T.walkShape(…)`, whose hook is called at each field's own type. The
  error is at the type's `derives` entry.
- **`static const val`** is a table made for the type, in place of a `static lazy val` made on its
  first use.

A clause in a template has no later moment to be checked in, so one that cannot be decided is an
error too, naming what it needed, for instance an annotation whose argument is computed at run time.
For a generic type a clause that reads only the shape is decided once; one that asks a type parameter
something is decided for each instance the program makes, and the error names the instance.

The set of derivations stays open as it is today: a library declares a trait and its template. A
derivation still gives a type one trait's members and nothing else.

## Inline functions

An **`inline`** function is copied into each call, after both have been checked. Its use is not
speed, which the compiler sees to by itself, but a parameter the body may rely on knowing:

```text
trait RegexInterpolation
  inline re(const self) -> Regex

impl RegexInterpolation for StringContext
  inline re(const self) -> Regex
    const require self.parts.length == 1, "a pattern has no holes; write `Regex(s\"…\")`"
    const val pattern = Regex(self.parts(0))
    pattern

isDate(text: string) -> bool = re"\d{4}-\d\d-\d\d".matches(text)
```

- **A `const` parameter takes a known value**, as stage 2 defines known, and an argument that is not
  is an error at the argument. `const self` says it of the receiver, which for an interpolated
  literal is its text. Inside the body the parameter may be read by a `const val`.
- **A `const val` in the body is evaluated for each call**, equal ones sharing one object where the
  value has no identity. So `isDate` holds a compiled pattern, and a bad pattern is an error at the
  literal.
- **An `if` or a `match` on known values keeps the branch taken.** Both branches have been checked, as
  with [`avin.target`](/spec/packages/#the-machine-in-an-expression).
- **Arguments are evaluated once, in order, before the body**, exactly as in a call. Making a function
  `inline` never changes what a call means.
- **It has one body and no table entry.** An inline function does not call itself, directly or through
  another inline one, is not `open` or `override`, and with a `const` parameter is not a function
  value. A trait's member with a `const` parameter is declared with it in the trait, and is called
  where the impl is known: not through a bound, nor on a value of the trait's type.

The `html` interpolator is the case with the most to gain. Where each hole stands is decided by the
template's text alone, so an inline `html` makes that list once, refuses a hole that no escaping
makes safe, and leaves for the run only the writing of the values.

## Code that builds code

The last stage is for a library that needs the expression it was given, and not only its value.
A `Code[T]` is a checked expression of type `T`, held while compiling. An inline function that
answers one is **run while compiling**, and the call is replaced by the code it answers:

```text
inline twice(action: Code[unit]) -> Code[unit] = quote:
  $action
  $action

twice(println("tick"))
```

- **To its caller it is an ordinary function.** A parameter `Code[A]` is given an `A` and a result
  `Code[B]` is a `B`: `twice` above is called as if it were `twice(action: unit) -> unit`. The types
  of a call are known from the declaration alone, before anything runs.
- **`quote:` makes code** of the expression after it or the block under it. In it, `$name` and
  `${expression}` put in a `Code[A]` where an `A` stands, or a constant as itself. In a string inside
  a quote, `$` is the string's own hole, as everywhere.
- **A quote is checked where it is written**, once, with `$action` standing for a value of its type.
  Code is only ever built of checked parts put where their types fit, so **the result is well typed by
  construction** and is not checked again. An error in a quote is its author's, at the quote.
- **`Code[T]` answers a few questions**: `text`, the expression as its source writes it; `constant`,
  its value where it is known, as an `Option[T]`; and `shape`, a [refined
  variant](/spec/refined-variants/) for the forms a library has shown it needs. The first is a
  comparison of two values, used [below](#an-assertion-that-shows-its-values).
- **Code exists only while compiling.** `Code` stands in the signature of an inline function and of
  the ordinary functions it calls to do its work. A `Code` cannot be kept in a `val` of the program,
  and an ordinary function taking one is called from no code that runs.
- **An argument that would leave its place is refused**, as for a [by-name
  parameter](/spec/by-name/#restrictions): a `return`, `break`, `continue` or `?` in it that leaves
  the argument. An argument put in twice runs twice, and one left out does not run; the signature
  shows it may, as `->` shows it for a by-name parameter.

### Hygiene

- **A name means what it means where it is written.** A quote's names resolve in the function's
  module, private ones included, whatever the caller has declared or imported. A name in an argument
  resolves at the call.
- **A local declared in a quote is new in every expansion**, so it never hides a name of an argument,
  nor is hidden by one.
- **There is no way around either rule**: no lookup of a name by its text, and no way to declare
  something the caller then sees.
- **A quote's local stays inside its quote.** Code naming it that is put anywhere else is an error of
  the inline function, at the quote.

These hold for stage 4 as well, whose bodies are the same thing with one quote.

## Limits

**Nothing outside the program is reached.** The evaluator is an interpreter in the compiler, and has
no operation for a file, a socket, a process, the environment, a clock or a random number. A
dependency's code therefore can do nothing while being compiled that it could not do by being read,
and there is no permission to grant. A program's data files stay
[embedded resources](/spec/resources/), read when it runs.

**It always stops.** Evaluation counts steps, never time, so a program that builds on one machine
builds on every one:

| | One `const val`, or one run of a code-building function | One clause at one call |
| --- | --- | --- |
| Steps (a call, an operation or a turn of a loop) | 10,000,000 | 100,000 |
| Memory held | 64 MiB | 1 MiB |
| Calls inside one another | 10,000 | 1,000 |

The figures are a starting point, to be set by measuring the first stage. `build { const-steps = … }`
in the manifest of the program being built raises the first for the whole program; a dependency's
manifest cannot. Inline calls inside one another stop at 64 levels, and what one call expands to at
100,000 nodes.

**Errors have two places**: where the evaluation began, and the innermost place that is the
program's own, with the calls between them:

```text
error: this constant cannot be evaluated: index 256 is out of range for length 256
 --> tokens.avin:33:44
   |
33 | private const val classes: ArraySeq[int] = table(257)
   |                                            ^^^^^^^^^^
   = in `classOf`, tokens.avin:21:14
   = called from `table`, tokens.avin:28:40
```

A binding met on the way is named: `` `now` reads the clock, which a constant cannot ``. A mistake in
an inline function's expansion is reported at the call. When the program traps in expanded code, the
trap names the call, as a trap of the core library does today, and a debugger shows the function as
an inlined frame.

## Effect on the tools

**Order of work.** Names and types are resolved for the whole program as they are now. Then constants
are evaluated, clauses decided and inline calls expanded, on the checked program, and lowering
receives a program with none of these forms in it. Only bounds of `within` are folded earlier, and
they contain no calls. A program with a type error evaluates nothing the error reaches.

**Incremental builds.** An evaluation depends on nothing but the program, so its answer is kept,
keyed by the fingerprints of the expression and of every function and constant it used, the machine,
the limits and the compiler. The fingerprints are those the
[instance cache](/compiler/#incremental-builds) already makes. An instance that reads a constant has
the constant's value in its key, and one holding an expansion has the expanded body in its own, so an
edit to an inline function lowers its callers again, and an edit that leaves a constant's value alone
lowers nothing. `avin check` keeps no cache today; it gets this one, which is small.

**Compile time.** A program that uses none of this pays for stage 2 alone: one attempt for each call
with a known argument to a function that has a clause. The build log gains a line `phase=evaluate` with
the evaluations made, reused and undecided and the steps they took, so a costly constant can be
found.

**The language server** types a program without evaluating it, so completion and hover never wait
for a constant. Diagnostics of evaluation follow the type errors, from the same cache, and an edit
abandons an evaluation under way. Hovering a `const val` shows its value, cut to a line. Going to a
definition and finding uses work inside a quote, which is ordinary checked code. A command shows what
an inline call expands to, as `avin expand <file>:<line>` does.

**`avin fmt`** formats an initializer, a clause and an inline body as it does any other, and the
block under `quote:` as a block, `$name` counting as a name. Formatting changes no meaning but one: a
condition's `text` keeps its own line breaks as single spaces, so a message does not follow the
formatter.

## Worked examples

### A pattern checked where it is written

`Regex` traps on a bad pattern now. One line in its `apply` reports it while compiling:

```text
object Regex
  apply(regex: string, groupNames: string*) -> Regex
    const require compile(regex).isOk, compile(regex).err.get.message
    compile(regex, groupNames*) match
      Ok(r) -> r
      Err(e) -> fail(e.message)
```

```text
val pair = Regex("(ab")
```

```text
error: Unclosed group near index 3
       (ab
 --> main.avin:1:18
  |
1 | val pair = Regex("(ab")
  |                  ^^^^^
  = the clause is at regex/regex.avin:4:5 of the standard library
```

- `compile` is the pattern compiler the program itself uses, in Avin. There is no second one in the
  compiler to agree with it.
- `Regex(line)`, with a pattern read from a file, is unknown: the call compiles to what it is today,
  with no extra check, and traps as today.
- `const val date = Regex(raw"\d{4}")` (stage 1) stores the compiled pattern in the program: a
  `Regex` holds its text, its program in `ArraySeq`s and its names, none of which change.
- With stage 4, `re"…"` above gives the same inside a function, with nothing to name.

### A codec that refuses a misused annotation

The JSON package's decoder with two checks and a table, using stages 1 to 3:

```text
derive JsonDecoder for T
  const require sharedKeys(T.shape()).isEmpty, sharedKeys(T.shape()).mkString("; ")
  const require T.walkShape(OmitCheck("")).problem == "", T.walkShape(OmitCheck("")).problem

  static const val keyTables: Vector[KeyTable] = T.shape().variants.map(keyTable)

  static decode(r: JsonReader) -> Result[T, JsonError] = T.build(FieldReader(r, keyTables))

// The keys two fields of one variant both have, each as a sentence.
private sharedKeys(t: TypeShape) -> Vector[string]
  val found = Buffer[string]()
  for v in t.variants
    val read = v.fields.filter(f -> not f.has(JsonOmit))
    for (f, i) in read.zipWithIndex
      for g in read.take(i)
        if keyOf(f) == keyOf(g) then found.addOne(
          s"`${g.name}` and `${f.name}` are both the key \"${keyOf(f)}\""
        )
  found.toVector

// Finds a field that is left out of the text and that nothing gives a value.
private data OmitCheck(problem: string)

impl ShapeTypeVisitor for OmitCheck
  variant(v: VariantShape) -> OmitCheck = self

impl OmitCheck
  field[F: JsonDecoder](f: FieldShape) -> OmitCheck
    val given = f.hasDefault or F.whenMissing().isDefined
    if problem != "" or given or not f.has(JsonOmit) then return self
    OmitCheck(s"`${f.name}` is marked `@JsonOmit` and has no default to be decoded as")
```

```text
data Person(@JsonKey("id") name: string, @JsonKey("id") code: int) derives JsonDecoder
data Score(name: string, @JsonOmit points: int) derives JsonDecoder
```

```text
error: `Person` cannot derive `JsonDecoder`: `name` and `code` are both the key "id"
 --> model.avin:1:76
error: `Score` cannot derive `JsonDecoder`: `points` is marked `@JsonOmit` and has no default to be decoded as
 --> model.avin:2:57
```

- Only the first clause can be written from the shape. The second asks each field's **type** what it
  is when absent, which a program may have answered with an impl of `Missable`; `walkShape` calls the
  hook at that type, and the evaluator runs the program's own `whenMissing`.
- `keyTable` is the package's function, unchanged but for its result: `KeyTable` keeps `Array`s today,
  which a constant may not hold, and would freeze them as `ArraySeq`s once filled. The table then
  costs a decoder no first use and no check for one.
- The rest of the template, its visitors and the code made for `walk` and `build` are untouched.

### An assertion that shows its values

`assert(total(cart) == 30)` can report only that it failed, so tests are written with `assertEq` and
every other comparison is bare. With stage 5 the core library writes:

```text
data CodeShape[T]
  // Two values of one type compared; `again` compares two others the same way.
  Compared[A](
      left: Code[A],
      right: Code[A],
      again: (Code[A], Code[A]) -> Code[bool],
  ) -> CodeShape[bool]
  OtherCode

inline assert(condition: Code[bool]) -> Code[unit]
  val text = condition.text
  condition.shape match
    Compared(left, right, again) -> quote:
      val a = $left
      val b = $right
      if not ${again(quote: a, quote: b)} then failCompared($text, s"$a%?", s"$b%?")
    OtherCode -> quote:
      if not $condition then fail("assertion failed: " + $text)

private failCompared(text: string, a: string, b: string) -> Nothing =
  fail(s"assertion failed: $text ($a and $b)")
```

```text
avin: trap: assertion failed: total(cart) == 30 (28 and 30) at cart_tests.avin:12:3
avin: trap: assertion failed: name < last ("zoe" and "adam") at cart_tests.avin:13:3
```

What `assert(total(cart) == 30)` becomes, as `avin expand` prints it:

```text
val a = total(cart)
val b = 30
if not (a == b) then failCompared("total(cart) == 30", s"$a%?", s"$b%?")
```

- **Each side runs once**, in order, whether or not the assertion fails, and the two texts are made
  only when it does.
- **Hygiene is what makes it right**: `assert(b < a)` with the caller's own `a` and `b` compares the
  caller's, and `failCompared` is found though it is private to the core library and unknown to the
  caller.
- **`again` keeps the comparison the checker chose**, a type's own `Eq` or `Ord` included. `A` is a
  [hidden parameter](/spec/refined-variants/#hidden-type-parameters), known to be one type for both
  sides, so the match is checked once for every comparison there will be.
- A message begins with `assertion failed` as before, so a test expecting that text still passes.

## What is refused

- **Text as code.** No function makes program text, tokens or an unchecked tree. Code is made only of
  checked quotes.
- **Declarations made by code.** No stage adds a type, a member, an impl, an import or a file. What a
  module declares is what its text says and its `derives` entries name, so a reader, the
  documentation and the language server see one program, and checking never waits for an evaluation.
  Types made from a schema of tables or a service's description are written by a program run for the
  purpose and committed, as the standard library's Unicode tables are.
- **Annotations that rewrite what they stand on.** An annotation stays a value a template reads.
- **New syntax.** A library names functions and interpolators; it adds no form to the grammar.
- **Names taken from the caller on purpose**, and any other exception to hygiene.
- **Files, the network and the environment while compiling**, with or without a setting.
- **Evaluating without being asked.** A plain `val` is never moved to the build, however constant it
  looks.
- **A type that depends on a value.** No evaluation chooses a type or an overload.
- **One function for every number of parameters.** Turbine's overloads need a way to be generic over
  a list of types, which is a question of the type system. Building the declarations with code would
  hide it, and is refused above.

## Alternatives weighed

| Alternative | Why not |
| --- | --- |
| **Macros over the syntax tree, checked after expansion** | The author's mistake is reported to each caller, in code the caller did not write; hygiene must be added rather than follow; and the language server must expand before it can type. Quotes checked where they are written have none of these faults, and cost the power to build ill-typed parts, which nothing found here needs |
| **Compiler plugins, or constants compiled and run as a native program** | A dependency's code would run with the rights of whoever builds; a build for another machine would answer for the wrong one; each constant would wait for clang and a link. An interpreter is slower for one long computation, and the limits make a long one a script's work |
| **A template that loops over a type's fields** in place of the walk | Refused in [derivation](/spec/derivation/#the-approach) already, and still: its body would be checked anew at each type. Stages 1 to 3 give a template what it lacked without that |
| **Only a `pure` function may be evaluated** ([verification](/spec/verification/#pure-functions)) | A pure function changes no object through a method and proves that it stops. A parser of patterns with its position in a field does neither, and is just what should be run. The evaluator meets the same end by stopping at an effect, and by counting |
| **A `const` mark on each function that may be evaluated** | The mark would spread over the whole core library, for a fact the evaluator finds by itself. Its cost is real: a package that adds logging to a function breaks a constant in another. A package that means to be used so says it with a `const val` of its own calling the function. [For the user to decide](#questions-to-decide) |
| **Every `val` evaluated where possible** | Builds would slow, and a value move between build and run, by edits that show neither |
| **A checking hook of its own for interpolators** | One use of stage 2, which serves ordinary calls too |
| **A separate word for a compile-time assertion** | `const require` is the clause the language has, with its message, its place and its rules |

## Building it

Sizes: **S** is one item for one agent, **M** two or three, **L** four or more. Each item ends with
its tests at `-O0` and `-O2`, and each stage with a release.

| # | Item | Size | Needs |
| --- | --- | --- | --- |
| 1a | The evaluator over the checked program: numbers, strings, data, tuples, functions, `match`, loops, objects, dispatch, traps with their calls, limits | L | |
| 1b | The intrinsics and the core library's computing bindings answered in the compiler | M | 1a |
| 1c | `const val`: parsing, the formatter, what it may read, cycles, scalars, strings, data and vectors as read-only data, bounds of `within` | M | 1a |
| 1d | Collections of any size and frozen objects of a class as read-only data | M | 1c |
| 1e | The cache of evaluations, keys, `phase=evaluate`, hover | M | 1c |
| 2a | Known arguments and unknown values; `require`, `where` and data invariants decided at calls; `should_trap` | M | 1b, 1e |
| 2b | `const require`; `Regex`, `html`, `BigDecimal` and the date patterns use it | S | 2a |
| 3a | `const require` in a template, for a type and for each instance | M | 2b |
| 3b | `static const val`; the JSON and configuration packages use both | S | 1d, 3a |
| 4a | `inline` and `const` parameters: checking, expansion, places, debug information, instance keys | L | 2b |
| 4b | `re"…"`, an inline `html`, decimal literals made once | M | 1d, 4a |
| 5a | `Code`, `quote:` and `$`: checking, expansion, hygiene, the language server, the formatter | L | 4a |
| 5b | `CodeShape`, `assert` over it, `avin expand` | M | 5a |

**How the evaluator is held to the run-time meaning.** Its test is the compiled program: the
execution corpus's functions that only compute are evaluated and run, and both must answer the same,
traps included. The editor grammars and the IntelliJ plugin follow in the item that adds each form.

**Recommended:** build stages 1 to 3 in order. They hold most of what the search above found, and add
two uses of one word to the language. Build stage 4 when they have been used. Leave stage 5 designed
and unbuilt until a second library needs it: today only `assert` does, and the compiler could
give `assert` its values by itself with far less.

## Questions to decide

1. **How far to go**: stages 1 to 3 now, 4 after them, 5 only when a second library asks, as
   recommended?
2. **Is a call certain to break its `require` an error**, as proposed, or a warning? An error may stop
   a program that compiles today, where the call was never reached.
3. **May a constant call any function that turns out to compute**, as proposed, or only one its author
   marked for it?
4. **The words**: `const val`, `const require`, `inline`, `const` before a parameter, `quote:` and `$`.
5. **May a constant read the package's own embedded resources?** They are named in the manifest and
   hashed already, and it would let a table be built from a data file with no script. The proposal
   leaves it out: large files would pass through the compiler, which resources avoid today.
6. **Is being generic over a list of types wanted**, for turbine's overloads? It is a design of its
   own.
