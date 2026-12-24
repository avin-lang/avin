---
title: Settled decisions
summary: Every language and project decision made so far, in one terse list — settled and open.
weight: 30
---

This page is the single record of decisions. A chapter of this specification elaborates each one; when
a decision changes, this page and the chapter change together.

## Settled

**Identity and direction**

- Avin is a natively compiled, garbage-collected application language with a deliberately small
  type system, a rich standard library and ergonomic syntax.
- Its type system, runtime and library are designed together: see [design choices](/spec/design/).
- Syntax stays very close to Sysl. Where Sysl has no form, this specification defines one in the
  same style.
- Execution speed is a primary goal.
- Programs are multi-threaded: threads run in parallel and share one garbage-collected heap.
- Typing is nominal. Classes instantiate objects; there are no duck-typed objects.
- Inference is a useful approximation of Hindley–Milner, not full HM: see
  [inference](/spec/generics/#inference).
- A call's type argument that nothing at the call decides stays open until the end of the
  enclosing function body, settled by the first later use that needs it (a branch it joins, a
  store, a use as a value of a known type). If nothing settles it, it is `Nothing` where the call
  names it only where a value is read out (settled 2026-11-04, below), and an error at the call
  otherwise.
- The compiler is written in Sysl. Self-hosting is optional.
- **The standard library is written in Avin.** Sysl is reached through
  [bindings written in Avin](/spec/sysl-bindings/), which the compiler turns into shims that Sysl
  checks. The runtime is written in Sysl.
- The domain is `avinlang.dev`. Compiler modules use `dev.avinlang.compiler`, and the standard
  library uses the reserved root `avin`. A library the project publishes outside the core library is
  a package in its own repository of the `avin-lang` organization, with modules under
  `dev.avinlang`: parser combinators are `github.com/avin-lang/parsing`, module
  `dev.avinlang.parsing`, written as literate Avin.
- Building the Kutter video editor natively is a long-term application goal.
- Sysl's Ada-inspired features (contracts and the like) are a long-term direction.

**Syntax**

- Functions and function types use `->`, never `=>`.
- `match` is postfix, with indented `pattern -> body` arms.
- `data` declares algebraic data types.
- Classes are final unless declared `open` or `abstract`; overriding requires `override`.
- Inheritance is written with `:`: `class C(…): Base(…), Trait`, one superclass with its
  constructor arguments and then traits, as in `trait A: B`.
- The receiver is implicit: members are in scope by their bare names, and `self` names the instance.
- Any method taking one argument can be called infix, `a max b` for `a.max(b)`, at the caller's
  choice: there is no annotation that permits or forbids it. There is no postfix form.
- An infix call names a method of its receiver's type, resolved as the dotted call is; it never
  falls back to a function `m(a, b)`, and a method of two parameters is not called infix with a
  tuple. It stays on one line unless the line ends with the method's name, and then the argument is
  the indented block below. Keywords such as `then`, `do`, `is` and `match` never name the method.
- A subclass's constructor evaluates the superclass's arguments, runs the superclass's body on the
  object, then stores its own parameters and runs its own body. The superclass's arguments cannot
  call a method or use `self`; a parameter's name in them reads the argument.
- A subclass's fields are its superclass's, in order, then its own. Fields are never overridden.
- Only public methods can be overridden. An override takes the same parameter types and yields the
  same result or a type seen as it with no conversion (covariant results; see the Proposed entry
  on override results below). An override cannot be
  private. A method with type parameters of its own is overridden by one declaring as many, matched
  by position (bounds, once they exist, must match too).
- An abstract method is a method without a body, allowed only in an `abstract` class; an abstract
  class cannot be instantiated, and every concrete subclass implements each abstract method.
- A call through a receiver whose static type is an `open` or `abstract` class reaches the override
  of the object's class; a call through a final class's type, and `super.m()`, are direct.
- `if` and `match` branches yielding different classes join to their nearest common superclass;
  where they have none, to the expected type when both conform to it, such as a trait.
- A class implementing a trait's method marks it `override`, whether the trait's method is abstract
  or has a default body, as an override of a superclass's method is marked. A trait's methods are
  public. A trait may override a default of a trait it requires, marked `override` and with a body;
  in every type conforming to it, its body replaces the default. Redeclaring a required trait's
  method without `override` is an error.
- A class conforms to a trait once: two different type argument lists for one trait, reached by any
  paths, are an error. A trait's own default bodies count as inherited implementations, so a
  superclass's method and a trait's default of one name, or two traits' defaults, must be overridden.
- A trait-typed call reaches the implementation through the class's method table, at a position the
  trait has in every conforming class's table (the whole program is known), so it costs one virtual
  call.
- A trait's abstract `val name: T` is supplied by a public field of that name of each conforming
  type: a class's `val` or `var` field, own or inherited, or a one-variant `data` type's field through
  an impl. A `var` field satisfies a `val`; a method or a private field does not. Read through the
  trait it is a method table entry the compiler fills with a method that loads the field; read
  through a class type it is the field. It is never assigned through the trait.
- Traits may hold state (settled, user, 2026-11-04). A trait declares a field with a value,
  `val name: T = expr` or `var name: T = expr`, and every class and object conforming to it stores
  one of its own. Through the class's type it is the class's field; through the trait, or a type
  parameter the trait bounds, it is read and assigned through method table entries the compiler
  fills with a method that loads or stores the class's field. Construction runs the superclass
  first, then stores the class's parameters, then computes the fields of the traits the superclass
  does not already conform to, a trait's required traits before it and each trait once, in the order
  of the `:` list, then runs the class body. A trait's field's value may read the fields initialized
  before it and uses `self` for nothing else. Only a class or an object conforms to a trait holding
  state, or requiring one that does: an impl of it for a `data` type, a built-in type or a tuple is an
  error. A class declaring a field of a trait field's name, or conforming to two traits that declare
  fields of one name, is an error.
- A trait may re-declare a method of a trait it requires without a body, marked `override`, with a
  narrower result (settled, user, 2026-11-04): `trait SortedMap[K, +V]: Map[K, V]` re-declares
  `override updated[W >: V](key: K, value: W) -> SortedMap[K, W]`, so a call through the sub-trait
  yields the sub-trait. The re-declaration takes the same parameters, type parameters and lower
  bounds and yields a result conforming to the overridden one, and shares its position in the method
  table, so one implementation serves both traits and must yield the narrowest result. Re-declaring a
  method that has a default makes it abstract again in the sub-trait: its implementers give their own.
  [Declarations](/spec/declarations/#trait).
- An `object` may extend an `open` or `abstract` class, constructed from the top down as a subclass
  is, overriding its methods and conforming to it; it implements every abstract member it inherits.
- A trait's method, or an overridable class method, may have type parameters of its own and be
  called dynamically. The whole program is known, so each list of its own type arguments that a call
  through a table uses gets a slot of its own in the table of every type implementing the method,
  filled with that type's implementation instantiated at those arguments; such a call also costs one
  virtual call.
- An `impl` adds methods and conformances, never state. Written in a class's or an object's module,
  its methods are the class's own; for a `data` or built-in type, or written elsewhere, they are
  called directly. Inside them the receiver is
  implicit, as in a class, with a one-variant `data` type's fields in scope by bare name.
- The methods of `impl Trait for Type` implement the trait's methods without `override`, and each is
  a method of the trait or of one it requires. A `data` type's method implementing a trait method is
  declared in an impl of that trait.
- A `data` type conforming to a trait gives every variant's descriptor the same method table, at the
  trait positions classes use, so a trait-typed call costs the same whatever the value is.
- A generic impl of a trait writes the type's parameters, in order, as its own:
  `impl[T] Show for Box[T]`. An impl without `for` may also name a type built from its parameters
  (settled 2026-11-04, below).
- Settled 2026-11-03: [bounds](/spec/generics/#bounds) are traits or classes, written `[T: A & B]`
  (spelled `+` until the intersection-bounds entry under [Proposed](#proposed) made `&` the one
  spelling).
  A value of a bounded `T` has its bounds' methods, `val`s and visible fields, and is a value of
  each bound's type; type arguments are held to their bounds where written and where inferred, and
  a bound's own type arguments are inferred from the argument. A call through a bound is direct in
  each instance, and goes through the method table only where the type argument is a trait type or
  an open class. An impl's type parameters take its type's bounds and write none of their own.
- Settled 2026-11-03: `Self` is written only in a trait's methods and names the implementing type;
  a trait mentioning it, itself or through a trait it requires, is only a bound. In its default
  bodies `self` is a `Self`. A trait type is a type argument for its own bound when it does not
  mention `Self`.
- Settled 2026-11-04 (user): [polymorphic recursion](/spec/generics/#polymorphic-recursion), a
  cycle of generic code whose type arguments grow on every round, is a compile-time error naming
  the cycle, through functions, methods, local functions, lambdas and calls through traits and
  bounds alike; recursion whose type arguments do not grow is legal. Checking never runs without
  end on it.
- [Variance](/spec/generics/#variance) applies only where both type arguments are reference types,
  so it never converts: `List[string]` is a `List[Any]`, `List[int]` is not. Tuple parts and
  function results are covariant and function parameters contravariant on the same terms.
- A variance error is reported in private members as in public ones; there is no escape for a
  private `var`. The methods an impl adds to a `data` type are not variance positions; the traits
  its impls name are, except a trait whose members are all static (revised 2026-11-19, below).
- Settled on the user's delegation 2026-11-19 (branch `static-traits`): **static members are not
  variance positions of a class or `data` type, and neither is a conformance to a trait whose
  members are all static** (with those of the traits it requires, at least one); the entry above
  read "the traits its impls name are" without exception, which refused `abstract class Vector[+T]`
  stating `impl[T] Buildable[T] for Vector[T]` with `static newBuilder() -> Builder[T, Vector[T]]`.
  Why it is sound: a static member is reached through a type, never a value. On the type, the call
  names the arguments (`Vector[Animal].newBuilder()` is that instance's own impl); through a bound
  `C: Buildable[A]`, `C`'s own impl at `C`'s own arguments runs, and a `Vector[Cat]` is a
  `Buildable[Cat]`, not a `Buildable[Animal]`, so `build[Vector[Cat], Animal](dog)` is refused. No
  value of the trait exists (a trait with a static member is a bound, not a type), so no value path
  from `Vector[Cat]` to `Buildable[Animal]` exists either. The one path left is a type parameter
  bounded by a widened instance, `U: Box[Animal]` with `U = Box[Cat]`: **a bound whose class or
  `data` type has a covariant or contravariant parameter reaches neither the type's static members
  nor its conformances to all-static traits** (`U.make(dog)` is an error saying to bound `U` by the
  trait). Kept as positions: a trait's own static members (a type conforming to `Take[Cat]`
  conforms to `Take[Animal]` through the trait's variance, so `trait Take[+A]` with `static take(x:
  A)` is refused), a trait requiring an all-static trait, and a conformance to a trait with any
  member of a value. Alternatives: exempting every trait's statics (unsound as shown); exempting
  only `impl` statics and not the trait argument (still refuses `Buildable[T]` on `Vector[+T]`);
  refusing static calls through every class bound (narrower than needed: an invariant class's
  bound widens nothing). Tests: `static_trait_variance`, `static_trait_variance_attacks`,
  `static_trait_variance_kept`, `programs/run/static_trait_modules`. Review with the user: the
  widening-bound rule is new and visible ("bound `U` by the trait declaring `make`").
- Settled on the user's delegation 2026-11-19 (branch `static-traits`): **a trait type may implement
  a trait whose members are all static, as its own conformance**: `impl[A] Buildable[A] for
  Set[A]`. It holds of the trait type itself, as the type a call names (`Set[int].newBuilder()`) or
  a bound's argument, and is not inherited by the trait's implementers (a `HashSet[A]` has its own
  or none) nor reached through a type parameter bounded by the trait type, whose argument may be
  any implementer. An impl of a trait with a member of a value for a trait type follows the same
  rule (the next entry). Why: a collection literal typed by a trait (`val s: Set[int] = {1, 2}`)
  needs a builder the trait type names, and a trait's conformance cannot be its implementers'
  (each builds its own collection). It is built on the impls for instances of a type, matched
  against the trait type exactly rather than through its subtypes. Alternatives: inheriting it
  (wrong: `HashSet`'s literal would build through `Set`'s builder); a companion object's
  `newBuilder` reached by name (the convention `Buildable` replaces). Tests:
  `trait_own_static_conformance`, `trait_own_static_refusals`, `programs/run/static_trait_modules`.
- Decided by the user 2026-11-26 (a library trait can be implemented for a trait type), its rules
  **Proposed** (branch `impl-for-trait`): **a trait type may implement any trait, as its own
  conformance**, `impl[K: JsonMapKey, A: JsonEncoder] JsonEncoder for Map[K, A]`. The rule for
  all-static traits above carries over unchanged: the conformance holds of the trait type itself,
  where the static type is the trait (the receiver of a call, a bound's argument, a field's type, a
  type argument however nested), is not inherited by the types implementing the trait, and is not
  reached through a type parameter bounded by the trait type. So a `HashMap` with its own impl and
  `Map`'s impl never both hold of one type, and "two impls of one trait never both hold of a type;
  there is no more specific wins" stands as written; two impls for one trait type, or one for a
  trait that already requires the trait, are overlaps under the existing check. The impl's methods
  take the value as the trait and reach the trait's own members through the object's table; they
  themselves are called directly, since the static type names them. Why: the type a map literal
  gets, `Map[string, A]`, has to be encodable by a library, and each implementing type keeps one
  answer of its own. Three points the existing rules did not decide, each taking the simplest
  answer:
  - **Types implementing the trait do not get the trait type's impl.** *Alternatives*: letting it
    reach every implementing type that has no impl of its own, with the type's own impl preferred,
    which would serve a program's own `class Cache : Map[K, A]` without an impl or a widening, but
    brings "more specific wins" into impl resolution, makes a type's conformance depend on impls
    its module never sees, and needs a rule for a type implementing two traits that each have an
    impl. **Review with the user**: whether that reach is wanted; today such a value is encoded by
    typing it as the trait (`val m: Map[string, int] = cache`).
  - **A value of the trait type is no value of the conformance's trait** (`val e: JsonEncoder = m`
    is refused unless `Map` requires it), and the impl gives every method of a value, default bodies
    included. Its object is of some implementing type, whose method table has that type's own
    entries for the trait or none, so the trait type's impl cannot be found from the object.
    *Alternatives*: wrapping the value in an object that carries the trait type's impl, which costs
    an allocation at each conversion and gives the wrapped value another identity and run-time
    type. **Review with the user**: whether the conversion is worth that.
  - **The static type decides**: a `HashMap` held as a `Map[string, int]` is encoded by `Map`'s
    impl, and held as a `HashMap` by its own, as a method an impl adds to a trait is chosen.
    *Alternatives*: dispatching on the object's type where it has an impl, which only the
    inheriting design above can do. **Review with the user** with the first point.
  `Eq`, `Hash`, `Display`, `Debug`, `Sendable` and `Boundary` stay a value's through its own type,
  and an impl of one for a trait type is refused saying so. Tests: `trait_type_impl`,
  `trait_type_impl_generic`, `trait_type_impl_refusals`, `trait_type_impl_values`,
  `trait_type_impl_missing`, `trait_type_impl_derived` (run and reject),
  `trait_type_impl_generic_trait`, `programs/run/trait_type_impl_modules`,
  `programs/reject/trait_type_impl_modules`, and two in `bound_tests.sysl`.
- A type pattern matches an object whose type conforms to the pattern's type through variance, as
  the checker's subtyping does: a `List[Dog]` held as an `Any` matches `List[Animal]`.
- Settled by the user 2026-11-04: [lower bounds](/spec/generics/#lower-bounds) on a function's or a
  method's own type parameters, written first: `[W >: T]`, `[W >: T: Display]`. A lower bound is a
  covariant position, so a covariant trait declares `put[W >: V](key: K, value: W) -> Bag[K, W]` as
  a virtual method; impl methods that are not variance positions are no longer the only way a
  covariant type takes its parameter in. A value of the bound is one of the parameter with no
  conversion, so a type argument is the bound or a reference type it is seen as. A call infers the
  join of the bound and the arguments, an error where they have none (`Any` until 2026-12-22, below);
  a written or expected type argument is held to the bound (the expected type's part is refined,
  proposed below). An override writes its method's lower
  bound or none. A type's and an impl's parameters take none.
- The built-in types belong to the core library's module, `avin`; a conformance of one is written
  there or in the trait's module. An impl that only adds methods may be written in any module
  (settled 2026-11-04, below).
- Functions and methods may be overloaded by parameter types. A call takes the most specific
  overload that accepts its arguments, chosen at compile time; an ambiguous call is an error.
  Same-named declarations with the same parameter types are an error.
- [Overloads](/spec/declarations/#functions) are the functions of one name in one scope. A block's
  local functions of a name hide every outer function of that name, whatever their parameter types,
  and a program's own top-level functions hide the prelude's of the same name.
- A local value (`val`, `var` or a pattern binding) and a local function of the same block may not
  share a name, whichever is written first (settled, user, 2026-11-04). In a nested block, a lambda
  or as a parameter of the enclosing function, a local may hide an outer local function like any
  outer name (settled, user, 2026-11-04).
- Generic local functions ([declarations](/spec/declarations/#functions)): a local function's type
  parameters follow the enclosing ones it shares, which its calls never write, so `pair[int](1)`
  writes only `pair`'s own. A local function's type parameter may not take the name of one already
  in scope rather than hiding it. Written type arguments and those an expected type gives a generic
  function used as a value are held to its bounds, as a call's are (settled, user, 2026-11-04).
- Choosing an overload tries integer literals and lambdas against each candidate's parameter; every
  other argument is checked once on its own, and only its type is tried. A literal fits any
  parameter that can hold it.
- An integer literal prefers its own type, `int` (or `long` for a literal too large for `int`), when
  that is all that separates the overloads: `f(1)` with `f(int)` and `f(long)`, or with `f(int)` and
  `f(real)`, calls `f(int)`. This applies only where no overload is the most specific, and only to an
  overload that is also the most specific by the arguments that are not literals; `f(1)` with
  `f(long)` and `f(real)` stays ambiguous, and a generic `f[T](x: T)` loses to `f(x: long)` by
  specificity before any literal rule applies.
- A method named without a call, `account.deposit`, is a function value bound to its receiver: a
  closure holding `account`, of the method's type without the receiver. Inside the class, a bare
  method name is the same closure over `self`. This holds for a method declared with a parameter
  list, `()` included; a method declared with none (settled by the user 2026-11-12, below) is called
  by its name and has no method value. One declared with an empty list `()` is a value only where a
  function type is expected (Proposed 2026-11-12, below).
- Settled 2026-11-03: a method value evaluates its receiver once, where the value is made. Through a
  trait-typed or open-class receiver it calls the implementation the object's class has, through
  the object's method table at each call; the object is fixed, so this is the implementation it had
  when the value was made. The class's type arguments come from the receiver's type; a method's own
  are written (`box.pair[bool]`) or decided by the expected function type, and one left undecided
  is an error. A method value takes every parameter, by-name ones still by name, and private
  methods are values only where they could be called. Two values of one method on one object are
  two closures, so `===` tells them apart.
- Settled 2026-11-03: `loop` is a statement that repeats its indented body (or `loop do body` on one
  line) until a `break` or `return` leaves it. `loop` is a keyword.
- Settled 2026-11-03: `do … while` tests at the end, so its body runs at least once. The body is an
  indented block closed by a line starting `while test`, or one statement written `do stmt while
  test`; an optional `else` runs when the test fails. `break` carries the loop's value as in
  `while`, `continue` runs the test, and the test cannot read names the body declared.
- `string` is a built-in type, not a class: it is final, has its own representation, gets its
  methods from the library through `impl string`, conforms to traits through `impl`, and is matched
  by the type pattern `s: string` like any other type.
- Settled 2026-11-03: the library's [string methods](/spec/types/#string) are `byteLength`,
  `charCount`, `isEmpty`, `nonEmpty`, `startsWith`, `endsWith`, `contains`, `slice`,
  `toUpper`, `toLower` (named `toUpperCase` and `toLowerCase` until the Proposed entry on one
  family of case names), `trim`, `strip`, `stripLeading`, `stripTrailing`, `repeat`,
  `replace` and `padTo` beside `padStart` and `padEnd`, with the reference library's names (user,
  2026-11-04), and, with the reference's names and behaviour (user, 2026-11-04), `stripPrefix`,
  `stripSuffix`, `capitalize` (only a lower-case first character changes), `stripMargin` with the
  bar or a given margin character (the characters up to U+0020 and the margin removed from each
  line's start, the terminators kept; spaces and tabs only since the Proposed 2026-12-13 entry
  on the everyday string methods), and `head`, `last`, `headOption` and `lastOption` of the
  characters, `head` and `last` trapping on the empty string. A slice traps at its call when its offsets are out of order or outside the string, or
  either falls inside a character; `repeat` traps on a negative count. Casing is the simple mapping,
  one character for one; stripping removes Unicode `White_Space`, and `trim`, as the reference's,
  the characters up to U+0020; `replace` replaces every occurrence, left to right and not
  overlapping, and an empty pattern occurs nowhere. Methods yielding a collection or iterator
  (`split`, `chars`, `bytes`) wait for the collections.
- Settled 2026-11-03: a built-in type's impl in the core library may declare a method as an
  `@intrinsic`, whose type takes the receiver first.
- Settled 2026-11-03, the searches revised 2026-11-04 by the user: `indexOf` (with an optional
  starting offset), `lastIndexOf` (with an optional last offset), `indexWhere` (with an optional
  starting offset) and `lastIndexWhere` answer a byte offset, -1 when there is none, as the reference
  library's do, and so do a sequence's `indexOf`, `indexWhere`, `lastIndexOf` and `lastIndexWhere`,
  each with the same optional bound; a string's `indexOf` and `lastIndexOf` take a `char` as well
  as a string. Offsets are bytes. A number is read
  whole: `toInt` and `toLong` take an optional `+` or `-` and ASCII digits, so `"+3"` is 3 and
  `"-0"` is 0, and refuse white space, separators and overflow (`"-9223372036854775808"` is a
  `long`); `toReal` is correctly rounded, takes decimal only, and refuses white space, `nan`, `inf`,
  hexadecimal and a value too large to be finite. Revised 2026-11-04 by the user to the reference
  library's: `toInt`, `toLong` and `toReal` answer the number and trap on a refusal with
  `For input string: "…"`, and `toIntOption`, `toLongOption` and `toRealOption` answer `None` for it.
  Proposed (branch `tour-ch13`): a text that does write a number, one the type does not hold, traps
  with `"99999999999" is outside int's range, -2147483648 to 2147483647` (`long`'s likewise, and
  `"1e400" is outside real's range`). *Why:* the text is a number, so "for input string" sent the
  reader looking for a stray character. Alternative: the one message for both.
- Settled 2026-11-04: the core library follows the reference language's library in names and
  behaviour unless it genuinely improves on it. `Option` has `isDefined`, `isEmpty` and `nonEmpty`
  (not `isSome`/`isNone`), `get` (trapping on `None`) and `filterNot`; there is no `orNull`, since
  there is no null. `char` has `isDigit`, `isLetter`, `isLetterOrDigit`, `isWhitespace`,
  `isSpaceChar`, `isUpper`, `isLower`, `isControl`, `toUpper`, `toLower` and `asDigit`,
  classifying by the Unicode Character Database. `isWhitespace` is true for the space separators
  except the non-breaking ones (U+00A0, U+2007, U+202F) and for U+0009 to U+000D and U+001C to
  U+001F, so it differs from `strip`'s `White_Space`; `isSpaceChar` is the categories `Zs`, `Zl` and `Zp`.
  `asDigit` is the digit's value in radix 36 (Unicode decimal digits give their value, ASCII and
  fullwidth letters give 10 to 35) and is -1 for any other character, never a trap.
- Settled by the user 2026-11-04 ([collections](/spec/collections/#maps-and-sets)): `Map[K, +V]` and
  `Set[A]` are traits, as in the reference library. The hash-based collections are `HashMap` and
  `HashSet`; `TreeMap` and `TreeSet` conform to `SortedMap[K, +V]` and `SortedSet[A]`, which require
  `Map` and `Set` and re-declare the updating methods with the sorted result. Map and set literals,
  `Map(…)`, `Set(…)`, `Map.empty`, `Set.empty` and the two builders make the hash-based ones, typed as
  the traits; `SortedMap` and `SortedSet` companions, and a literal where one is expected, make tree
  ones. A method putting a value in takes `[W >: V]`. An update through a trait answers the same
  kind; `map`, `collect` and `flatMap` through the trait answer a hash-based collection. Maps and sets
  of different kinds with equal contents are equal, through the traits and `Any`, and hash alike. A
  map has no `mkString` of its own: it joins its entries as pairs, `(a, 1)`, through `Iterable`'s.
  The ordered operations take the reference library's names (user, 2026-11-04): `headOption` and
  `lastOption`, `head`, `last`, `firstKey` and `lastKey` (trapping when empty), `minAfter(k)` (the
  least at least `k`), `maxBefore(k)` (the greatest less than `k`), `rangeFrom` and `rangeTo`
  (inclusive), `rangeUntil` (exclusive), `range` (from inclusive, until exclusive), `iteratorFrom`
  (and a map's `keysIteratorFrom` and `valuesIteratorFrom`), and `reverseIterator`, which the
  reference's sorted collections lack and which is kept; the tree is balanced by weight, each side
  at most three times the other.
- Settled by the user 2026-11-04: the elementary functions are a module, `avin.math` ([system library](/spec/system-library/#avin-math)),
  with the reference library's names, called as `math.sqrt(x)` after `import avin.math` or imported
  by name: `Pi` and `E`; `sqrt`, `cbrt`, `exp`, `expm1`, `log` (natural), `log10`, `log1p`, `pow`,
  `hypot`; `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)`, `sinh`, `cosh`, `tanh`;
  `floor`, `ceil`, `rint` (ties to even), `abs`, `max`, `min` (NaN when either is, `-0.0` below
  `0.0`), `signum`, `toRadians` and `toDegrees`. All take and give `real`, follow IEEE 754 and
  never trap: `sqrt(-1.0)` is NaN, `log(0.0)` negative infinity. Not methods on `real`. Settled on
  the user's delegation 2026-11-19: `abs`, `max`, `min` and `signum` also have `int` and `long`
  overloads (the only functions here with an integer meaning; `math.abs(int.MinValue)` traps as a
  negation does, and `math.max(1, n)` on an `int` `n` calls the `int` one), written in Avin; the
  generic `max`/`min`/`clamp` of `ordering` stay for other types and the several-argument form. A
  call no overload accepts already names every overload (`no overload of `math.max` accepts these
  arguments; the overloads are …`); the two contradictory "expected" errors came from `real` being
  the only candidate. Branch `math-int-overloads`. The reference's `round`, which answers a `long`,
  is left out until real-to-integer rounding is decided with the conversions. Bindings: one
  runtime function per function, over the methods of Sysl's `Float` on `real`, since a binding names
  a function and these are methods.
- A generic overload is compared by the same rule as any other: `f(x: int)` is more specific than
  `f[T](x: T)`, which accepts an `int` while `f(int)` does not accept a `T`.
- Whether a parameter is by-name does not distinguish overloads. An argument some candidate takes by
  name is delayed; an overload that takes it strictly evaluates it once, at the call.
- An overloaded function used as a value needs an expected function type, which chooses the
  overload. `main` cannot be overloaded.
- Methods overload by the same rules, among the methods of a name the receiver's static type has,
  inherited ones included. A method is identified by its name and parameter types: an override, a
  trait implementation and a method table position each match by both, so a subclass overrides one
  overload and inherits the others. `override` matching no inherited parameter types is an error.
- A clause is a line of the function's name and arguments followed by `=`, a guard or indented
  guards; a line of the same name followed by `->` or nothing is another declaration, so two
  abstract overloads may follow each other.
- A class's parameter list is its one constructor. Class parameters are private immutable fields
  (`val` makes one public and read-only, `var` public and mutable), and the statements in the class
  body are the constructor's code, run top to bottom when an instance is created.
- Inside a class, a local, a parameter or a local function hides a member of the same name, and a
  member hides a top-level declaration; `self.name` always reaches the member. In the class body,
  a class parameter's name is its field, so it reads what an assignment to a `var` stored.
- A private member is private to its class's module, not to one instance or one class: any code of
  the module may use it on any instance (the 2026-12-12 entry "`private` means the declaring
  module" below widened this from the class's own code).
- A class body cannot `return`. A field declared in the body without a type has its initializer's.
- [Initialization](/spec/declarations/#initialization) is checked at compile time. Through the last
  field's initializer, a class or object body uses `self` only to read a field already set and to
  assign a field: a method call in any spelling (bare name, `self.m()`, `super.m()`), passing,
  storing or returning `self`, a method value of `self`, and a lambda or local function using a
  field or `self` are errors.
  An `open` or `abstract` class's body runs before its subclasses' fields are set, so the limits
  hold for the whole of it, and it never calls a method a subclass may override.
- An [object](/spec/declarations/#object) is made once, before `main`; its name is a value of its own
  type and cannot be called. It shares its name only with its companion class, whose constructor
  the name is in call position, while the bare name and `Name.member` are the companion.
- Module-level `val`s, `var`s and `object`s initialize before `main`, each after the values its
  initializer reads directly or through the functions it calls, the rest in declaration order; a
  cycle is a compile error naming the chain.
- Every function declaration parameter has an explicit type.
- A [default argument](/spec/declarations/#default-and-named-arguments) is evaluated at each call
  that omits it, in the declaring function's scope, and may use the parameters before it. Named
  arguments follow the positional ones, in any order; the arguments written at a call are evaluated
  in the order written, then the omitted ones' defaults in parameter order. Names and defaults belong
  to a declaration: a function value is called by position. A variant takes its fields by name too.
  The default of a by-name parameter is delayed like any argument to it.
- Settled 2026-11-03: methods and class constructors take defaults as functions do. A method's
  default sees `self`, the receiver's members and the parameters before it; a constructor's sees the
  parameters before it and no `self`. Defaults belong to the method that introduces the parameter:
  an override, and a method implementing a trait's, takes them and may not declare its own, so a
  call's defaults are the same whichever class's method runs. A trait method's defaults apply through
  the trait's type. A method of one required parameter and defaults may be called infix.
- A function may be defined by [clauses](/spec/declarations/#clauses): its signature with no body,
  then lines `f(patterns) = body`, tried in order. A clause is guarded inline,
  `f(n) | n > 0 = body`, or by an indented block of `| condition = body` lines in which `| _` always
  holds; when every guard fails, the next clause is tried. Clauses must cover every argument, and a
  clause counts toward that only through an unguarded body.
- Comparison patterns bind a name or `_` beside one literal bound or between two (`n < 0`,
  `0 <= n < 10`), and `n + k` matches an integer of at least the positive literal `k`, binding the
  value minus `k`. Both go wherever a pattern does, on integers (comparisons also on bytes, chars
  and reals), and they count toward exhaustiveness, as literals and ranges do, except comparisons
  on a real, which a NaN fails (the `tour-ch4` entry under Proposed).
- Variadic parameters are written `values: T*`; by-name parameters are written `value: -> T`, with no
  memoization.
- Blocks yield their last expression. `if`, `while` and loop values follow Sysl.
- All of Sysl's operators are supported, including comparison chains.
- Built-in types are lowercase (`int`, `bool`, `string`, `unit`, `char`, `real`, `iN`, `byte`);
  other types are PascalCase; functions and methods are lowerCamelCase. These are conventions, not
  syntax rules.
- `int` is `i32` and `long` is `i64`; they are the only integer aliases. Signed integers of any fixed width are available.
  There are no unsigned integer types. `real` is binary64, and there is no single-precision type.
  `char` is a Unicode scalar.
- `byte` is an octet (0–255) for binary data, with bitwise operations and no arithmetic.
- Integer overflow traps. `+%`, `-%`, `*%` wrap and `+|`, `-|`, `*|` saturate, explicitly.
- A sequence is indexed by calling it: `xs(i)`, and `xs(i) = v` to assign. Sequences implement
  function types, and any library type can implement a function type through `apply`.
- `[1, 2]` is an immutable `Vector`, `{1, 2}` a `Set` and `{"a": 1}` a `Map`, unless the expected
  type asks for another collection (`val b: Buffer[int] = [1, 2]`), which the literal then builds.
  `{a: 1}` means `{"a": 1}`. `{}` is the empty Set and `Map.empty` the empty Map.
- `x :: xs` prepends to an immutable `List`, and `head :: tail` is a list pattern, for recursive
  list code. `::` is right-associative.
- Settled 2026-11-03: `List[+T]` is the core library's `data` type with variants `Cons(first, rest)`
  and `Nil`. `::` and list patterns always mean the core library's `List`, whatever `List`, `Cons`
  or `Nil` name where they are written. Every `List` method loops rather than recursing, so no
  length deepens the stack, and lists compare and hash by contents and order lexicographically when
  their elements are ordered.
- Sequences are matched with the brackets that build them: `[]` matches any empty sequence and
  `[a, b]` any sequence of exactly two elements.
- `Buffer` is the only growable mutable sequence, and `Deque` the mutable sequence for both ends.
  There is no mutable list type: every collection has a builder, through one library trait, and
  `List`'s builder appends in constant time and yields an immutable `List`.
- `..` and `..<` expressions construct iterable `Range` values.
- An array is made with every element set, by `Array.fill(n, value)`, `Array.tabulate(n, f)`,
  `Array.empty()` or `Array(a, b, c)` (see "A collection is made by naming its type and listing its
  elements" below); Avin has no null, so no array holds an unset element.
  `xs(i)` calls `xs.apply(i)`, `xs(i) = v` calls `xs.update(i, v)`, and the compound, `:=` and `++`
  forms evaluate `xs` and `i` once. A call with untyped arguments before `=` is an assignment, so a
  local function's declaration types its parameters or has none.
- A range's step is set with `by`; a step of zero traps, and iteration never steps past the limit or
  the type's largest or smallest value.
- A `for` with `yield` is comprehension sugar over `map`, `flatMap` and filtering; a `for` without
  `yield` loops over the source's iterator.
- The collection hierarchy is rooted at `Iterable`, and `Iterator` is itself `Iterable`.
- `print` and `println` are ordinary library functions (settled 2026-11-04). Both take any values, shown as
  interpolation shows an `Any` (below), and separate several with `, `, which is not a tuple; `println` ends with a newline and `print`
  does not. `print()` writes nothing and `println()` writes a bare newline; `eprint` and `eprintln` are
  the same for standard error. `println(debug(x))` selects `Debug`.
- `debug(x)` yields `x`'s `Debug` form as a string. `Writer` writes strings (with `writeChar`,
  `writeInt`, `writeField` and `writeSpaces` beside `write`); `FormatSpec` is `width`, `precision`
  and `left`; `toString()` is a default body of `Display`.
- Settled 2026-11-04 (user): a value of `Any` or of any trait is shown by the type it has at run time.
  `Any` and every trait meet `Display` and `Debug` whatever they declare, as every type meets `Eq`:
  such a value meets those bounds, has `display`, `debug` and `toString()` and is interpolated, and
  renders through its own type's implementation, found through its type record, so `Seq[int]` prints
  as the vector it holds. It does not convert to `Display` or `Debug` as a value, so a value of either
  trait holds only objects that implement it, and is still shown through its method table. A type with no implementation of its own renders as its name (`Cat`,
  `Box[int]`; a function value `<function>`), never an address. Static types keep their rule: a
  class or data type needs its own `Display` to meet the bound or be interpolated, a type parameter
  its bound's. A trait takes no impl of `Display` or `Debug`: its values are shown by their own types,
  which keeps one rule.
- Settled 2026-11-04 (user): `print`, `println`, `eprint` and `eprintln` are each ONE ordinary
  library function taking `values: Any*`, with no other overloads, and the compiler treats them as
  it treats any function: none, one or several values, several separated by `, `. `println(1, pet,
  xs)` with `pet: Pet` and `xs: Seq[int]`, a function value and a class with no `Display` all print,
  each shown as that `Any` is in an interpolated string (by its type's own `Display`, or its name). A
  sequence is one value; only `xs*` spreads it, as for any repeated parameter, and then only a
  sequence of `Any` or of references. As a value `println` is a `(Vector[Any]) -> unit`. **The cost
  is stated plainly: a program that prints through them boxes every number, `char`, `bool` and `unit`
  argument, makes a vector of the arguments, and gives every type record its rendering entry**, since
  any value may reach `Any`'s rendering; a string or an object is passed as it is. A program that
  wants none of that writes to `StandardOutput` through a `Display` bound.
- A built-in type conforms to a trait through an impl. Each such impl takes its own copy of every
  default body of the trait it does not implement (see the Proposed entry on default bodies for
  built-in impls, which replaced the rule that a built-in implements every method).
- A variant's fields take defaults, each a function of the fields before it, as a constructor's
  parameters do.
- Avin has Sysl's full string interpolation and formatting.
- An interpolated string is a method call on `StringContext`: `p"a $x b"` is
  `StringContext(["a ", " b"]).p(x)`. `s`, `f` and `raw` are library methods, and a program defines
  its own interpolator by implementing a trait for `StringContext`.
- A user-defined interpolator is visible where it is imported (settled by the user, 2026-11-04): in
  the module that declares it, in a file importing that module whole, and in a file importing one of
  its declarations by name. `s`, `f` and `raw` need no import. A module that merely imports another
  does not pass its interpolators on, and using one that is not in scope is an error naming the
  module to import.
- Interpolated literals follow Scala's lexing (settled 2026-11-04). A backslash and a `"` or
  `\` after it are skipped as a pair, so `raw"a\"b"` holds `a\"b`, `raw"a\"` is unterminated and
  `raw"a\\"` ends, holding two backslashes; `$"` is a double quote and `$$` a dollar sign in every interpolator. The lexer reads
  no escape: a part reaches `StringContext` as written, and only `s` and `f` process escapes, so
  `p"\d"` is fine and `s"\d"` is an error. A backslash is otherwise an ordinary character
  (`raw"C:\dir"`, `\$name` still interpolates).
- Nested helper functions see their enclosing scope. Closures are full closures, and `return` inside a
  lambda is local to the lambda.
- `match` is a value-producing expression with full destructuring.
- A tuple needs no parentheses where it fills the rest of a line: `= a, b`, `return a, b`, a
  block's line. Bindings take tuples apart (`val q, r = divmod(n, d)`), and `a, b = b, a` is a
  multiple assignment: a statement that makes the whole right side before storing anything, with
  compound forms that read every place first. Its places are `var` locals, `var` fields and module-level
  `var`s, each field's object evaluated before anything else.
- Inside brackets whose commas separate items (call arguments, tuple and collection literals), a
  `return` or `break` value stops at the comma, so `f(a = return 1, b = 2)` has two arguments; a
  parenthesised `return 1, 2` is two tuple items, and `return (1, 2)` returns a tuple. An indented
  block inside the brackets starts a line again, up to a last line that closes the brackets, whose
  comma ends the block; a one-line lambda body never takes a comma list.
- Actors are built into the language: `actor` declares one.
- State machines are built into the language: `machine` declares one, and `state` declares each of
  its states.
- Slate's `dal` is not part of Avin.
- `Any` holds a value of any type. A value converts to it at a single site (an argument, a binding,
  an assignment, a field, a result, a tuple part written out, a branch expected to yield one), never
  inside a container. A string, a tuple and a `data` value need no box, being objects whose header
  names their type; numbers, `char`, `bool` and `unit` are boxed.
- A type pattern `x: T` matches a value whose run-time type is `T`, a subclass of it or a class
  conforming to it, with type arguments compared exactly. One that can never match is an error; one
  covers only where the matched value's type already conforms to `T`. In a clause a type pattern
  naming the parameter's own type is an error.
- Every type has `==` and a hash. Built-in types, strings, tuples and `data` compare and hash by
  value; class instances, `object`s and closures by identity, which always agree, until the class
  implements or derives `Eq`. `derives Eq, Hash` gives both from the same fields; implementing one
  of `==` and the hash without the other is an error. Keeping a hand-written pair consistent is the
  programmer's responsibility.
- `==` between two values whose static types share no common type is a compile error. On `Any` and
  on trait-typed values `==` is decided at run time through the type's entries: values of different
  run-time types are unequal. `===` stays defined only on reference types; where it meets an `Any`,
  a trait or a type parameter, see the identity entry settled on 2026-11-05.
- Settled 2026-11-03: the operator traits are the core library's `Eq` (`equals(other: Self) ->
  bool`), `Hash` (`hash() -> long`), `Ord: Eq` (`compare(other: Self) -> int`, with `less`,
  `lessOrEqual`, `greater` and `greaterOrEqual` defaulting from it), and `Add`, `Sub`, `Mul`, `Div`,
  `Rem` (`add`, `subtract`, `multiply`, `divide`, `remainder`, each `(other: Self) -> Self`) and `Neg`
  (`negate() -> Self`). Every type conforms to `Eq` and `Hash` implicitly; `==` on a type parameter
  still needs a bound that is or requires `Eq`. The built-in types implement the traits their
  operators have, in the core library, and an operator on a built-in type is the machine's
  operation, in generic instances too.
- Settled 2026-11-03: an impl of a trait may bound the type's parameters further (`impl[T: Ord] Ord
  for Box[T]`), making the type conform only for type arguments meeting them; on data types and
  classes, for any trait.
- Settled 2026-11-03: a conformance through such an impl to a trait that is also a type holds
  wherever one is decided: at conversions (as a covariant type argument too), in type patterns, and
  for calls of the trait's methods, which an instance missing the bounds does not have.
- Settled 2026-11-03: a generic type's derived `Ord`, `Display` and `Debug` are impls bounding each
  parameter by the trait, so they hold where the type arguments implement it.
- Settled 2026-11-03: arrays compare and hash by contents (`===` stays identity); arrays and lists
  display as `[1, 2, 3]`, their `Debug` as `["a", "b"]`, each only when the elements do.
- Settled 2026-11-03: `derives` takes `Eq`, `Hash`, `Ord`, `Display` and `Debug`. A class derives
  from its constructor parameters, plain, `val` and `var` alike, and not from fields its body
  declares; a data type from each variant's fields. A class derives `Eq` and `Hash` together, and
  `Ord` only with an `Eq` by the same fields, derived or its own; a data type has both already, so
  deriving them there changes nothing. `Display` writes `Name(a, b)`, each field in its own `Display`
  form, and a variant without fields as its name; `Debug` writes the same shape with each field's
  `Debug`, so strings inside are quoted. A width pads the whole. Deriving a trait the type also
  implements, or one a field's type does not implement, is an error naming the field. A generic data
  type's derived `Ord` holds for the type arguments that are ordered; deriving `Display` or `Debug`
  on a generic type, and `Ord` on a generic class, needs the parameters bounded by the trait where
  the type declares them.
- Settled 2026-11-03: every data type has `Display` and `Debug` without `derives`, where its fields
  have them, conditional on its type arguments as a derived one is; `derives Display, Debug` on a
  data type means the same. An impl of the type's own replaces the automatic one, with no conflict.
  A field without the trait leaves the type without it, which is an error only where a use needs it,
  naming the field. A program that never shows a value compiles none of this code. What `derives`
  and the automatic impls name are the core library's traits, whatever the module declares or
  imports under the same names.
- `x.equals(y)` and `x.hash()` may be called on a value of any type parameter, bounded or not.
- Settled 2026-11-03: a type argument a call's arguments decide is the
  [join](/spec/generics/#inference) of the types they give it where a value is read out, as two
  branches' types are joined; the first argument does not decide it alone, so `cat :: dogs` is a
  `List[Animal]` with nothing expected. An expected type decides it first; an invariant or
  contravariant use decides it for good. Two classes with no common superclass join to the one trait
  they share that every other trait they share is a parent of; sharing several unrelated traits is
  no join, an error naming them, rather than a choice among them. The same holds for branches.
- Settled 2026-11-03: the names an [`is` pattern](/spec/operators-and-control-flow/#is) binds are in
  scope where its test is known to have matched: the `then` branch of an `if`, the body of a
  `while`, the right operand of `&&`, and for `is not` the `else` branches and the right operand of
  `||`, with `!` swapping the two. After an `if` whose one branch never finishes, the rest of the
  block sees the other branch's names. `a is P(v) || b is P(v)` binds no `v` for the whole. A
  condition binds a name once, and its names may shadow the enclosing block's.
- Settled by the user 2026-11-09: **data updates are written `with { … }` with field paths**
  ([Changing fields](/spec/declarations/#changing-fields-with)): `p with { pos.x = 3, name = "a" }`
  is a new value of `p`'s type, each named field replaced and every other one `p`'s; a path rebuilds
  only the values along it, a shared prefix once. Paths go through data fields only; a method is
  never named; a path named twice, or a field beside a path inside it, is an error; an index is a
  syntax error suggesting the whole field; values are read against the leaf field's type; the base
  is evaluated first, then the values left to right; an unknown field is reported with the nearest
  one. `with` is a keyword only after an operand and before `{`, binding as a postfix tail.
- Settled by the user 2026-11-09 ("union types are great"): **limited union types**
  ([union types](/spec/unions/)). (1) A union `A | B` is written only in annotations: parameters,
  results, `val`s, fields, type arguments and aliases (`type Num = int | long`). (2) It is never
  inferred: the branches of an `if` or a `match` join as before. (3) It compiles to an anonymous
  tagged sum. (4) `match` takes it apart by type pattern, exhaustively: a member left uncovered is an
  error, and `_` is allowed. (5) `?` combines distinct error types into a union: a function returning
  `Result[T, IoError | ParseError]` may `?` a `Result[_, IoError]` and a `Result[_, ParseError]`.
  Intersection types stay deferred. The further rules are under [Proposed](#proposed).

**Project and tooling**

- A project lists packages; a package has an `avin.hocon` manifest; a module is a directory.
- A program's root is a directory, and each directory under it is a module named by its path from
  the root (`a/b` is `a.b`). The root directory's own files are the root module, which has no name
  and holds `main`; they take no header. Every other file begins with `module a.b`, naming the module
  its directory makes it part of. A program of one file is compiled alone, and its header, if any,
  names its module.
- A module's files share one namespace: what one declares, every other sees by its bare name, its
  `private` declarations included. Another module's declarations are reached only by importing them,
  per file: `import a.b.X`, `import a.b.{X, y as z}`. There is no wildcard import. An unknown
  import, an import of a private
  declaration and an import of a name the file's module declares or another import already binds are
  errors; an unused import is not.
- A file sees its own module's declarations, then its imports, then the standard library's public
  declarations in module `avin`, which need no import; the nearer hides the farther. Program modules
  may not be `avin` or under it.
- Modules may import one another in a cycle; module-level values initialize in the order their uses
  need across the whole program.
- A class and its companion object are in one module, in any of its files.
- One `avin` command does everything: build, run, test, deps and config.
- Testing is built in: `@test`, `@tests`, setup and teardown, and the built-in runner.
  Every feature ships with tests.
- `avin build file.avin` writes `./file` by default; `-o` overrides it. A failed build leaves
  existing output untouched.
- The collector is Sysl's `sh.sysl.gc`, shared with Slate. Its API may change if Slate changes with
  it.
- The compiler's untyped AST, typed HIR, lowered IR and LLVM output are kept as distinct stages.
- A class and its companion object use each other's private members, in both directions (as all
  code of their module does, since 2026-12-12).
- An initializer's dependencies count every lambda it makes as if it were called, and every function
  it calls in full, whatever branch is taken, so a cycle that no run could follow is still rejected.
- Settled on the user's delegation 2026-11-15 (built on branch `concrete-impls`; replaces the
  earlier rule that an impl covers every instance of its type): **An impl of a trait may be for an
  instance of a generic data type or class**, `impl FromPg for Vector[byte]`, or for a partly applied
  one, `impl[K] Show for Map[K, int]` or `impl[T] Show for Box[Option[T]]`, since the rule for the
  concrete case covers those unchanged: the type conforms where it is such an instance, its parts
  matched exactly (no variance: a `Vector[Nothing]` is not a `Vector[byte]` here) and seen through
  its superclasses, the impl's parameters taking the parts and then held to their bounds. Its
  members, static ones included, are the type's at those instances, found by every path that finds
  an impl: a call on the value or the type, a call through a bound, a bound held where a type
  argument is written, a trait value and its method table, a type pattern on an `Any`, and a
  template walking a field of that type; a member of the type's own of the same parameter types is
  hidden there. The impl belongs in the module of the type or of the trait, as any impl of a trait
  does (the core library's `Vector` takes one in the trait's module). **No overlap**: two impls of
  one trait may not both hold of any instance, so an instance impl beside the type's own impl of the
  trait is allowed only where the instance misses that impl's bounds (`byte` is no `FromPg`), and two
  instance impls only where no instance matches both; there is no specialization, no "more specific
  wins". A missed bound keeps the two apart only if it is missed for good: where a module other than
  the impl's own and the core library could still write the impl meeting it, one that names both
  the bound and the type without importing a module that imports it, the two overlap and the
  diagnostic names that module. A parameter of a partly applied instance may be any type, so it
  meets every bound. `Eq`, `Hash`, `Sendable` and `Boundary` are a type's at every instance alike and
  take no instance impl. An instance impl of `Display` or `Debug` for a data type is an impl of the
  trait of its own, so the type has no automatic one at its other instances, as with any impl of
  the trait. Why: a PostgreSQL client needs `bytea` as `Vector[byte]` beside a generic
  impl for arrays, and every domain with a byte string, a matrix of reals or a map of strings meets
  the same need; refusing overlap keeps a conformance one answer everywhere, decided where the impls
  are written. Alternatives weighed: specialization, the most specific impl winning (complex, with
  unsound corners where a generic body relies on the general impl); a library byte-string type for
  `bytea` (does not help the next domain); leaving it (forces `bytea` through `byte: FromPg`, element
  by element). Review with the user: whether the core library should stay fixed in the overlap
  rule (it could in principle add a conformance later, but it changes with the compiler), and
  whether a module of the instance's arguments should also be allowed to declare such an impl.
- The singleton declaration keeps the keyword `object`.
- A program's binding shims are one Sysl package that depends on the runtime's, built into one
  archive the program links in place of the runtime's, so all of a program's Sysl code shares one
  copy of Sysl's library. The archive is cached by a hash of the shims, the Sysl version and the
  runtime's source.
- A binding is a top-level function. Across the boundary a `bool` is a byte and a `char` its code
  point; `string` and `Array[byte]` are copied each way.
- A data type mirrors a Sysl enum or struct with `@sysl("module.Name")` on its declaration. An
  enum's variants are matched by name and their fields by position; a struct is mirrored by one
  variant named as the type, whose fields are matched by name. A mirror has no type parameters and
  never holds itself. An integer field takes any Sysl integer, converted with a check in each
  direction, so a Sysl `usize` is mirrored by a `long`.
- Settled by the user 2026-11-03: **Sysl collections cross the binding boundary as copies.** A Sysl
  slice or `Buf` of a boundary type in a result becomes a fresh Avin `Vector[T]` (or a fresh
  `Array[T]`, where the binding declares one); an Avin `Array[T]` or `Vector[T]` parameter of a
  boundary type is copied into a Sysl slice. Collections nest, inside one another, `Option`,
  `Result` and mirrors' fields. `Array[byte]` stays a bulk copy to and from `[]u8`. No other Avin
  collection crosses.
- Settled by the user 2026-11-04: **A Sysl function may fill an Avin array** ([Sysl
  bindings](/spec/sysl-bindings/#filled-arrays)). An `Array` of `byte`, an integer type, `real`,
  `bool` or `char` that is a binding's own parameter (a handle method's too) is copied into a `[]T`
  the Sysl function may write, and copied back into the array element by element when it returns;
  the shim keeps the array as a root of the thread's stack from before the call until the copy
  back, which runs after the result is made. The representation is a copy, not a view of the
  array's own elements: the collector never moves an object, but a Sysl slice of memory it does
  not own has no owner, so a Sysl function that kept it would read freed memory once the call
  returned; a copy keeps Avin memory out of Sysl. Every other array crossing into Sysl (of other
  elements, or inside an `Option`, a `Result`, a collection or a mirror's field) goes in as a
  `[]const T`, so a Sysl type that could write into it is refused at the binding instead of
  silently losing the writes. A `Vector` stays a `[]T` copy: it never changes, so nothing is lost.
- `Option[+T]` and `Result[+T, +E]` are `data` types of the core library, written in Avin, with
  their methods in an `impl`. See [errors](/spec/errors/#option-and-result).
- Settled by the user 2026-11-04 ("follow the reference library"): `Option`, `Either` and `Result`
  take lower bounds where the reference library's methods have them, so a value taken in may be
  wider than the one held and the result widens to it: `getOrElse[B >: T](default: -> B) -> B`,
  `orElse[B >: T](other: -> Option[B])`, `contains[T1 >: T](x: T1)` and
  `zip[T1 >: T, U](other: Option[U]) -> Option[(T1, U)]` on `Option`; `getOrElse[R1 >: R]`,
  `orElse[L1 >: L, R1 >: R]`, `contains[R1 >: R]`, `flatMap[L1 >: L, R2]` and
  `filterOrElse[L1 >: L]` on `Either`; `getOrElse[U >: T]`, `flatMap[U, F >: E]` and
  `orElse[U >: T, F]` on `Result`. On an `Option[Cat]`, `getOrElse(dog)` is an `Animal`. This
  replaces the earlier reading that the impl's parameters, not being variance positions, needed no
  bound: they still are not, but only a lower bound widens the result. `==` compares a value of a
  type parameter with one of a parameter it is the lower bound of. `joinLeft` and `joinRight` keep
  their shapes, `Either[Either[C, R], R]` and `Either[L, Either[L, C]]`, since a method takes one
  lower bound per parameter and the reference's evidence form has no counterpart.
- Settled by the user 2026-11-04 ("follow the reference library"): an unknown type argument still
  open at the end of its body, that the call's parameters and result name only where a value is read
  out, is `Nothing`: `None` alone is an `Option[Nothing]`, `Left(1)` an `Either[int, Nothing]`,
  `Ok(1)` a `Result[int, Nothing]`, `[]` and `Vector.empty()` a `Vector[Nothing]`. A later use in the
  body still settles it first. A covariant `Nothing` argument is any type, a value type's too, since
  no value has it: an `Option[Nothing]` is an `Option[int]`, in a declared type, an argument and a
  type pattern. An unknown named anywhere else (an invariant or contravariant argument, a lambda's
  parameter) or nowhere stays an error asking for the type: `Buffer()`, `Map.empty()`, `{}`. A
  `Buffer[Nothing]` could hold nothing, and a module's `val b = Buffer()` would only fail later, at
  the first store, so the error stays where the type is missing.
- Settled by the user 2026-11-04: the core library has `Either[+L, +R]`, with `Left(value)` and
  `Right(value)`, because the reference library has it. It follows that library's `Either` in names
  and meaning and is right-biased: `isLeft`, `isRight`, `fold`, `swap`, `map`, `flatMap`,
  `getOrElse`, `orElse`, `contains`, `exists`, `forall`, `filterOrElse`, `toOption`, `toList`,
  `toVector`, `foreach`, `iterator`; `merge` on `Either[A, A]`, `joinLeft` and `joinRight` on the
  nested shapes; `Either.cond(test, right, left)`. `Option` gains `toRight(left)` and
  `toLeft(right)`. Defaults are by name and take lower bounds as `Option`'s do (above). There is
  no left projection (`swap` serves), no `?` on an `Either`, and no conversion between `Either` and
  `Result`, which stays the type for failure. See [errors](/spec/errors/#either).
- `?` returns from the function or lambda it is written in, so that one's result type must be
  declared or, for a lambda, known where it is written, at least in shape (an `Option`, or a `Result`
  with its error type known; see the `lambda-question-shape` entry). It cannot leave a delayed
  argument or a class body.
- Builders are the trait `Builder[-A, +C]` (`addOne`, `addAll`, `result`, and, as the reference
  library's, `clear`, which every builder defines and which readies a spent one for a new
  collection, `sizeHint`, a hint that changes no result, and `knownSize`, -1 where a builder does not
  know it cheaply); a collection's companion
  object makes one with `newBuilder[T]()` (the reference library's names, user 2026-11-04), and a sequence literal is built through the expected
  collection's, so a program's own class with such a companion is written as a literal too. A `List`
  literal is built from the back with `::`, since `List` is a data type.
- A collection literal compared with `==`, `!=` or an ordering takes the other