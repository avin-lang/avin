---
title: Derivation through shapes
summary: Library-defined derivation, where the compiler describes each data type and class as a shape, and a trait's own module says once how to derive it, checked at compile time and compiled per type.
weight: 25
---

Any trait can be derived. Besides the core library's `Eq`, `Hash`, `Ord`, `Display` and `Debug`, a
trait's module writes a **derive template** once, against the **shape** the compiler gives every
data type and class: its variants, their fields, each field's name, position, default and
annotations. A type that says `derives JsonEncoder` gets an ordinary impl, compiled for that type
alone, whose calls on the type's fields are written for each field's own type and look nothing up
at run time.

The aim is that a library such as a JSON codec is as complete written this way as written by hand:
encoder and decoder traits, derivation for data types and classes, renamed and omitted fields,
defaults, a discriminator for sum types, errors that name the path to the bad value, and a decoder
that streams. The [worked example](#a-json-library) below is that library's core.

## The approach

Generic code over a type's fields needs, for each field, a call at that field's own type, so that
`string` fields encode as strings and `int` fields as numbers, each call direct. Avin has no
type-level lists, and macros are deferred, so the question is who writes
those calls.

| Approach | What it needs | Verdict |
| --- | --- | --- |
| **The compiler walks the fields, calling the library's hooks** | A hook method generic over one type parameter; the compiler calls it once per field, at the field's type | **Chosen** |
| A type is converted to a tuple of its fields, and the library writes instances over tuples | Code generic over a tuple's arity, which Avin does not have: one instance per arity, names and annotations carried beside, an intermediate tuple per conversion | Rejected |
| The template loops over the fields, the loop unrolled per type | A name for "this field's type" inside the loop (a path-dependent type) and a body checked anew at every expansion: a macro by another name | Rejected |
| Descriptions read at run time | Lookups by name and boxing on every call | Rejected: cost the call site does not show |

The template is checked once, generically, like any generic code. What is checked for each deriving
type is the hook: it is found on the visitor type the template names, and each field's type must
meet the bound it declares, a failure reported at the `derives` entry, naming the field.

## Shapes

The core library declares the descriptions, as plain data:

```avin
data TypeShape(
    name: string,
    moduleName: string,
    variantCount: int,
    variants: Vector[VariantShape],
    annotations: Vector[Annotation]
)

data VariantShape(
    name: string,
    index: int,
    fieldCount: int,
    fields: Vector[FieldShape],
    annotations: Vector[Annotation]
)

data FieldShape(
    name: string,
    index: int,
    hasDefault: bool,
    annotations: Vector[Annotation],
    fieldType: FieldType
)

data FieldType(
    name: string,
    moduleName: string,
    arguments: Vector[FieldType],
    parameter: bool,
    narrowing: Option[TypeNarrowing] = None,
    partNames: Option[Vector[string]] = None
)

data TypeNarrowing(
    base: FieldType,
    interval: Option[TypeInterval],
    hasPredicate: bool,
    literals: Vector[TypeLiteral] = []
)

data TypeLiteral
  StringLiteral(value: string)
  IntegerLiteral(value: long)
  CharLiteral(value: char)
  BoolLiteral(value: bool)

data TypeInterval
  IntegerInterval(low: long, high: long)
  RealInterval(low: real, high: real, highExcluded: bool)
  CharInterval(low: char, high: char)

typeOf[A]() -> FieldType // any type, in generic code the instance's

impl FieldType
  isOption() -> bool // whether it is the core library's Option
  root() -> FieldType // the type at the end of the chain of bases, or itself
  interval() -> Option[TypeInterval] // what every value lies in: its own, or the nearest base's
  literals() -> Vector[TypeLiteral] // every value of a type limited to listed ones, or empty
  hasPredicate() -> bool // whether it or a base has a `where`
  text() -> string // as source writes it: Map[string, Vector[int]]
  qualifiedText() -> string // each named type after its module: avin.Map[string, app.Item]

trait Annotation

impl FieldShape // and the same on TypeShape and VariantShape
  annotation[A: Annotation]() -> Option[A] // the first annotation of type A
  has(a: Annotation) -> bool // whether a is among them, by ==
```

- **A data type's shape** has one variant per variant, in declaration order, each with its fields.
  The single-line form has one variant, of the type's name. `moduleName` is the module declaring the
  type, empty for a file with no module header, so two types of one name in two modules have two
  shapes that differ.
- **A class's shape** has one variant, of the class's name, whose fields are its constructor
  parameters, plain, `val` and `var` alike, in order: what the built-in derivations read. Fields
  its body declares take no part. A repeated parameter is a field of type `Vector[T]`.
- **A field's shape holds its declared type**, `fieldType`, as data: the type's name, the module
  declaring it and its type arguments, each a `FieldType` in turn.
  - A built-in type (`int`, `string`, `Any`) has the empty module; the core library's types have
    `avin`.
  - A type with no name is named for its form, in lower case, with the empty module: `tuple` with
    its items, `function` with its parameters and then its result, `union` with its members.
  - `partNames` has the names of the parts of a [named tuple](/spec/types/#named-tuples), one for each
    item, and is `None` for every other type. `text()` writes them, `(name: string, age: int)`.
    `==`, `hash` and printing leave them out: a tuple is one type whatever its parts are called, so a
    field's `(name: string, age: int)` is `==` to what `typeOf` answers for the tuple, which has no names.
  - A type alias is seen through; an opaque type is itself.
  - `parameter` is set where the type is one of its own type's parameters, `A` in `data Box[A](value:
    A)`: a shape is one for every instance of the type, so it names the parameter, not what an
    instance puts there. The walk below reaches the instance's type.
  - `narrowing` says [what a ranged or predicate type admits](#what-a-ranged-type-admits), and [which
    values a literal type has](#what-a-literal-type-admits), wherever in the field's type it stands: an
    `Option[Pages]`'s argument has it.
- **A shape is constant data.** The shapes of a type, its variants and its fields are module values
  private to the type's module, built only of literals, so the compiler makes them itself and writes
  them as read-only data: nothing runs before `main` to make them, and code reading a field of one
  is compiled to the field's value. A type
  has them where it derives a trait through a template or carries annotations, and no other does;
  every data type derives `Display` and `Debug` through the core library's templates unless it
  implements both itself, so every other data type has its shape.
- The core library declares `TypeShape`, `VariantShape`, `FieldShape`, `FieldType`, `TypeNarrowing`,
  `TypeInterval`, `TypeLiteral`, `typeOf`, `Annotation`, `Shaped`, and the visitor and builder traits below, in the prelude's module.

## Derive templates

A trait's module says how to derive it with a `derive` declaration: the trait's methods and static
members, written once for a type named after `for`.

```avin
derive JsonEncoder for T
  encode(out: JsonWriter) =
    T.walk(self, FieldWriter(out, T.shape))
    out.endObject()
```

- **One template per trait, in the trait's module**, as a conformance lives in the trait's or the
  type's module. A second template for a trait, or one in another module, is an error. A trait
  without one cannot be derived: `derives X` is then an error saying that X has no derivation. A
  `derives` entry finds the template in its own module, in a module its file imports from, or in
  the core library.
- **The body is an impl's body**: every abstract method and static member of the trait, defaults left
  alone or replaced, each checked against the trait's as an impl's is. `T` stands where an impl names
  its type, and `self` is a `T`. `T` is any name the header gives.
- **`T` conforms to the trait and to the core's `Shaped`**, and to nothing else. `Shaped` gives the
  template the static members below. `Shaped` is named nowhere else: written as a bound anywhere but
  a template, it is an error.
- **The template is checked once**, where it is declared, like any generic code; errors in it are
  the template author's and are reported there, and nowhere else: a type deriving a trait whose
  template has errors reports nothing more.
- **Each deriving type gets the template's body as its impl**, with `T` the type. Its names resolve
  as the template's do, in the trait's module, and each call of a member of `Shaped` on `T` is
  replaced by code written for the type's own variants and fields, which follows.
- **A template keeps what it computes once for a type** with a
  [`static lazy val`](/spec/declarations/#values-of-the-type-static-lazy-val), as any impl does: each
  deriving type keeps its own, and a generic one one for each of its type arguments, computed on its
  first read. A decoder keeps its table from a key to a field there, built from `T.shape` the first
  time the type is decoded, and every later decode finds a key with one lookup:

```avin
derive FromPairs for T
  static lazy val tables: Vector[Map[string, int]] = T.shape.variants.map(fieldTable)
  static fromPairs(pairs: Vector[(string, string)]) -> Result[T, string] = T.build(PairReader(pairs, tables))
```

```avin
trait Shaped
  static shape -> TypeShape
  static typeOf() -> FieldType
  static variantOf(value: Self) -> VariantShape
  static walk[V: ShapeVisitor](value: Self, visitor: V) -> V
  static walkPair[V: ShapePairVisitor](a: Self, b: Self, visitor: V) -> V
  static build[B: ShapeBuilder[E], E](builder: B) -> Result[Self, E]
  static walkShape[V: ShapeTypeVisitor](visitor: V) -> V
```

### Walking a value

`T.walk(value, v)` calls `v.variant` with the value's variant, then `v.field` once per field of that
variant, in order, then `v.finish` with the variant, each call taking the visitor the one before
returned. `finish` does nothing unless the visitor's type says otherwise:

```avin
trait ShapeVisitor
  variant(v: VariantShape) -> Self
  finish(v: VariantShape) -> Self = self

// for data Shape = Circle(radius: real) | Rect(width: real, height: real), the compiler writes:
value match
  Circle(r) -> visitor.variant(CIRCLE).field[real](CIRCLE_RADIUS, r).finish(CIRCLE)
  Rect(w, h) -> visitor.variant(RECT).field[real](RECT_WIDTH, w).field[real](RECT_HEIGHT, h).finish(RECT)
```

Each arm passes its own variant's shape, so what a hook reads of it is known where the arm is
compiled: `v.fieldCount > 0` in `Rect`'s `finish` is `true`.

**The field hook is not in the trait**, because its bound is the deriving library's own: a visitor
type declares one method `field` with exactly one type parameter of its own, `field[F: Bound](f:
FieldShape, value: F) -> Self`. The hook is resolved for each deriving type, on the visitor type the
template passes to `walk`: the code written there calls it once per field, at the field's type. A
visitor type without such a method, and a field whose type misses any of `Bound`'s traits, are
errors at the `derives` entry, the second naming the field (`Variant.field` in a type of several
variants). A class's fields are read from the object, plain private parameters included.

`T.walkPair(a, b, v)` is the same over two values, for equality and ordering: it calls
`v.variants(T.variantOf(a), T.variantOf(b))`, and, where the two are the same variant, `v.field(f, x,
y)` per field with both values' fields; where they differ, the visitor `variants` returned is the
result. `T.variantOf(x)` is the shape of the variant `x` is, a class's one variant for a class, and
`T.shape` the type's.

```avin
trait ShapePairVisitor
  variants(a: VariantShape, b: VariantShape) -> Self
  // and field[F: Bound](f: FieldShape, a: F, b: F) -> Self
```

A hook that passes a field's declared type on lets a codec see what a value does not keep, such as
the names of a [named tuple](/spec/types/#named-tuples). The impl for tuples writes an object where
the type it is given has names, and an array otherwise:

```avin run
trait Encode
  encode(t: FieldType) -> string

impl Encode for int
  encode(t: FieldType) -> string = s"$self"

impl[A: Encode, B: Encode] Encode for (A, B)
  encode(t: FieldType) -> string =
    val parts = [self.0.encode(t.arguments(0)), self.1.encode(t.arguments(1))]
    t.partNames match
      Some(names) -> names.zip(parts).map((n, p) -> s"\"$n\":$p").mkString("{", ",", "}")
      None -> parts.mkString("[", ",", "]")

data Fields(out: Vector[string])

impl ShapeVisitor for Fields
  variant(v: VariantShape) -> Fields = self

impl Fields
  field[F: Encode](f: FieldShape, value: F) -> Fields =
    Fields(out :+ s"\"${f.name}\":${value.encode(f.fieldType)}")

derive Encode for T
  encode(t: FieldType) -> string = T.walk(self, Fields([])).out.mkString("{", ",", "}")

data Box(size: (width: int, height: int), at: (int, int)) derives Encode

data Shelf(box: Box) derives Encode

main() = println(Shelf(Box((3, 4), (0, 9))).encode(FieldType("", "", [], false)))
```

```text output
{"box":{"size":{"width":3,"height":4},"at":[0,9]}}
```

### Describing a type

`T.walkShape(v)` walks the type with no value in hand: for every variant, in declaration order, it
calls `v.variant`, then `v.field` once per field, then `v.finish`, each call taking the visitor the
one before returned. It is what a static member of a derived trait is written with: a description of
a type made before any value of it exists.

```avin
trait ShapeTypeVisitor
  variant(v: VariantShape) -> Self
  finish(v: VariantShape) -> Self = self
  // and field[F: Bound](f: FieldShape) -> Self

// for data Shape = Circle(radius: real) | Rect(width: real, height: real), the compiler writes:
visitor.variant(CIRCLE).field[real](CIRCLE_RADIUS).finish(CIRCLE)
  .variant(RECT).field[real](RECT_WIDTH).field[real](RECT_HEIGHT).finish(RECT)
```

The hook takes no value: its `F` is the field's type, and what it does with `F` goes through `Bound`,
so a static member of the bound describes the field's type, a call compiled for that type:

```avin
trait Schema
  static schema(seen: Vector[FieldType]) -> string

impl[A: Schema] Schema for Option[A]
  static schema(seen: Vector[FieldType]) -> string = A.schema(seen) + "?"

derive Schema for T
  static schema(seen: Vector[FieldType]) -> string =
    val me = T.typeOf()
    if seen.contains(me) then return me.text()
    T.walkShape(SchemaWriter(seen :+ me, me.text() + " =")).text

impl SchemaWriter
  field[F: Schema](f: FieldShape) -> SchemaWriter =
    SchemaWriter(seen, text + " " + f.name + ": " + F.schema(seen))
```

- The hook is found, and each field held to its bound, as a value walk's is: a visitor type without
  it and a field whose type misses the bound are errors at the `derives` entry.
- A generic type is described at each instance: in `Box[int]` the hook's `F` for `value: A` is
  `int`, while `f.fieldType` names the parameter `A`.
- **A recursive type is the template's to end.** The hook's call of `F`'s static member is an
  ordinary call, so nothing is expanded while compiling, and a description that follows `Tree` into
  `Tree` for ever is a loop like any other. A template ends it by the instances it has met, as
  above, writing a type met again by name. It keeps `T.typeOf()`, not the shape's name: `Box[int]`
  and `Box[string]` share a shape, and so do two `Item`s of two modules, but never a `typeOf`.
- A class is described as a data type of one variant is, an open or abstract one included.

Code that wants only data reads it from the shape, with no hook: `f.fieldType.name`,
`f.fieldType.arguments`, `f.fieldType.isOption()`.

### Which instance: `typeOf`

`T.typeOf()` is the instance the impl is compiled for, as a `FieldType`: its name, its module, and
its type arguments, each in turn the instance's own type with its own arguments. Where `T.shape`
is one for every `Box`, `typeOf` in `Box[Option[int]]` is `Box` of `app` with the argument
`Option` of `avin`, whose argument is `int`.

```avin
derive Named for T
  static id() -> FieldType = T.typeOf()

Box[int].id().qualifiedText()      // app.Box[int]
Box[string].id().text()            // Box[string]
Box[int].id() == Box[string].id()  // false
```

- **Every argument is resolved**: `parameter` is set nowhere in it, and `partNames` is `None`, since an
  instance is compiled without the names of tuples' parts. A type argument of any form is
  described as a field's declared type is, a tuple, a function type and a union by their forms, an
  alias seen through; a union is the same whatever order its members are written in, and has them in
  the order [`walkMembers`](/spec/unions/#what-a-union-value-can-do) calls in: `string | int` is
  `int | string`.
- **It is the instance's identity.** Two descriptions are `==` exactly where they describe one
  type, and equal ones hash alike, so a `FieldType` keys a `Set` or a `Map` of the types a template
  has met. `qualifiedText()` spells it with each named type after its module, `app.Box[app.Item]`, a
  readable name two types of one name in two modules do not share; `text()` leaves the modules out.
- **It costs a read.** The description is made at compile time for each instance, as read-only
  data, and equal descriptions are one object; nothing runs to make it. A template keeping
  something per instance in a `static lazy val` keeps one for each instance, as above.

Any other code asks the same of a type with the core library's function `typeOf[A]()`, which describes
the type written, or in generic code the type `A` is in the instance compiled:

```avin run
describe[A](value: A) -> string = typeOf[A]().text()

main()
  println(describe([1, 2]))
  println(describe(Some("a")))
  println(typeOf[Map[string, int]]().arguments.length)
```

```text output
Vector[int]
Option[string]
2
```

It is the type the program was compiled with, not a test of the value: at an `Any` it is `Any`.

### What a ranged type admits

A [ranged or predicate type](/spec/contracts/#ranged-and-predicate-types) describes itself by what its
declaration narrows, in `narrowing`: its `base`, the `interval` after `within` if there is one, and
whether there is a `where`. So a library that writes a schema, a form or a database column reads the
limits a program has already declared:

```avin run
type Percent = int within 0..100
type Teen = Percent within 13..19
type Even = Teen where self rem 2 == 0

trait Limits
  static limits() -> string

derive Limits for T
  static limits() -> string = T.shape.variants(0).fields.map(shown).mkString(", ")

shown(f: FieldShape) -> string
  val range = f.fieldType.interval() match
    Some(IntegerInterval(low, high)) -> s"from $low to $high"
    Some(i) -> i.text()
    None -> "any"
  s"${f.name}: ${f.fieldType.root().text()}, $range"

data Form(score: Percent, age: Teen, seats: Even, count: int) derives Limits

main()
  println(Form.limits())
  println(typeOf[Even]().hasPredicate())
  println(typeOf[Even]().narrowing.map(n -> n.base.text()))
```

```text output
score: int, from 0 to 100, age: int, from 13 to 19, seats: int, from 13 to 19, count: int, any
true
Some(Teen)
```

- **`narrowing` is the declaration's own.** `Teen`'s has the base `Percent` and the interval 13 to 19;
  `Even`'s has the base `Teen`, no interval, and a predicate. `Percent`'s limits are found in `Teen`'s
  `base`, so following `base` reaches the root.
- **`interval()` is the interval a value lies in**: the type's own, or the nearest one down its bases,
  which is the narrowest since each lies inside the next. `hasPredicate()` says whether any `where` on the
  way must hold too, and `root()` names the type whose operations and encoding the values have.
- **The ends are exact values** of the number type or `char` the interval orders: a `long` for every
  integer type, a `real`, a `char`. Both are always there, `long.MaxValue` where the declaration says so. An
  interval of integers or characters written `lo..<hi` is given by the last value it admits, `0..<8` as 0
  to 7; only a `real` one keeps `highExcluded`, as no `real` is the last below another worth naming.
- **Of a predicate it says only that there is one.** The rule is code, asked of a value with
  `T.contains` or `T.admit`.
- A distinct type narrows nothing, and is the root of a range over it. An [opaque
  type](/spec/declarations/#opaque-types)'s `within` and `where` belong to its module, as its
  representation does, and its description says nothing of them.
- It is part of the description, so it costs what the description does: read-only data, and nothing runs to
  make it. `==`, `hash` and printing leave it out, since a type's name, module and arguments already say
  which type it is.

### What a literal type admits

A [literal type](/spec/unions/#literal-types) describes itself by its values, so a library can write
them as a schema's enumeration, a form's choices or a column's check:

```avin run
type Method = "GET" | "POST"
type Open = "auto" | int

trait Choices
  static choices() -> string

derive Choices for T
  static choices() -> string = T.shape.variants(0).fields.map(shown).mkString("\n")

shown(f: FieldShape) -> string
  val values = f.fieldType.literals()
  val said = if values.isEmpty then "any" else values.map(v -> v.text()).mkString(", ")
  s"${f.name}: ${f.fieldType.root().text()}, $said"

data Request(method: Method, version: 1 | 2, path: string) derives Choices

main()
  println(Request.choices())
  println(typeOf[Option[Method]]().arguments(0).literals())
  println(typeOf[Open]().literals())
```

```text output
method: string, "GET", "POST"
version: int, 1, 2
path: string, any
[StringLiteral(GET), StringLiteral(POST)]
[]
```

- **Each is a `TypeLiteral`**, holding the value itself, to be compared and printed; `text()` writes it
  as source does. An integer is held as a `long`, and `root()` says whether it is an `int`'s.
- **They stand in `narrowing.literals`**, whose `base` is the type the literals are of. A set of literals
  is one type whatever order they are written in, so it has one description: its values, and its
  `name`, are in the order the program first writes the set in, or from the least where only
  [type arguments](/spec/unions/#literal-types) bring it together.
- **`literals()` is never a part of the answer.** It lists every value the type may have, or none. A
  predicate type over a literal type has its base's, some of which its `where` may refuse, as
  `hasPredicate()` says. A union of literals of several types, `"auto" | 0`, has them all, a member at a
  time. A union with any other member, `"auto" | int`, has none, since a value may be neither; its
  `arguments` describe each member, the literal one with its values.
- `true | false` is `bool`, and lists nothing.

### Building a value

`T.build(b)` makes a `T` from what a builder supplies. The builder chooses the variant, then names
the fields **in any order**, so a decoder reads its input as it comes:

```avin
trait ShapeBuilder[E]
  variant(t: TypeShape) -> Result[int, E] // the variant's index
  next(v: VariantShape) -> Result[Option[int], E] // the next field's index; None when done
  duplicate(f: FieldShape) -> E
  // and field[F: Bound](f: FieldShape) -> Result[F, E]
  //     missing[F: Bound](f: FieldShape) -> Result[F, E]
```

What the compiler writes, for each variant, is equivalent to:

```avin
var slot0: Option[F0] = None // one slot per field, each at its own type
var slot1: Option[F1] = None
while b.next(VARIANT)? is Some(i)
  i match
    0 -> if slot0.isDefined then return Err(b.duplicate(FIELD_0))
         else slot0 = Some(b.field[F0](FIELD_0)?)
    1 -> …
val x0 = slot0 or else field 0's default or else b.missing[F0](FIELD_0)?
val x1 = …
Ok(Variant(x0, x1))
```

- The builder's `field` and `missing` are its hooks, found and held to the fields as a visitor's
  `field` is; `E` is what the builder's type gives `ShapeBuilder`.
- `variant` is asked even of a type with one variant, so a builder can read what opens a value
  there.
- A field never supplied takes its **default** where its declaration has one, evaluated as the
  constructor would, seeing the fields before it; otherwise the builder's `missing` decides, so a
  library can let an absent `Option` be `None`.
- An index out of range from `variant` or `next` is a bug in the builder, and traps with a message
  naming the type or the variant.
- A class is built through its constructor, a repeated parameter passed as its vector. An abstract
  class cannot be built, nor an open one, whose value could be any subclass: a template that calls
  `build` cannot derive for either, an error at the `derives` entry naming the reason. `walk`,
  `walkPair` and `variantOf` are allowed on both, and a subclass inherits the conformance, so it
  walks as its superclass.

## Annotations

An annotation is a **value of a type implementing `Annotation`**: a data value or an `object`,
written with `@` before a type or a class (on the line before it), or a variant, a field or a class
parameter (on the same line). Its arguments are those of a call of its name, evaluated once, before
`main`, when the shape is made, and stored there. Traits, objects and functions take no annotations
of this kind, nor do a function's parameters.

```avin
data JsonKey(name: string)
impl Annotation for JsonKey

object JsonOmit: Annotation

@JsonTag("kind")
data Shape derives JsonEncoder
  @JsonKey("circle") Circle(radius: real)
  Rect(width: real, height: real)

data Person(@JsonKey("full_name") name: string, age: int, @JsonOmit score: int = 0)
```

A template reads them from the shape: `f.annotation[JsonKey]()` is the field's `JsonKey`, if any;
`f.has(JsonOmit)` whether it carries the object. An annotation no template reads is allowed; one
whose name resolves to no type or object, or to one not implementing `Annotation`, is an error. A
misused annotation, such as `@JsonOmit` on a field with no default, is not rejected while compiling:
it fails when a value is decoded. The compiler's own annotations, `@test`, `@tests`, `@intrinsic`
and `@sysl`, stay its own and are not in shapes.

## `derives` with a library trait

`data Order(id: long, lines: List[Line]) derives JsonEncoder` makes the compiler declare, in the
type's module, `impl JsonEncoder for Order` whose body is the template's with `T` as `Order`, and
whose `walk` and `build` are written for `Order`'s shape.

- **`derives` ends the header, on the header's own line.** A header too long for one line breaks
  inside its parentheses, and `derives` follows the `)`. On a line of its own, on a variant, an
  object or a trait, `derives` is an error saying where it goes.
- **Errors name the field.** Where a field's type misses the hook's bound, the error is at the
  `derives` entry: *`Order` cannot derive `JsonEncoder`: field `lines` has type `List[Line]`, which
  does not implement `JsonEncoder`* (here because `Line` does not). Deriving a trait the type also
  implements is an error, a conformance stated twice.
- **Recursion needs nothing.** The derived impl is a conformance, declared before any body is
  checked, so `data Tree(label: string, children: List[Tree]) derives JsonEncoder` holds through
  `List`'s bounded impl and its own; the calls recurse at run time as hand-written ones would.
- **Generic types derive conditionally**, as the derived `Ord`, `Display` and `Debug` do: `data
  Box[A](item: A) derives JsonEncoder` is `impl[A: JsonEncoder] JsonEncoder for Box[A]`, so a
  `Box[int]` encodes and a `Box` of a type without an encoder does not. Where the hook's bound is
  another trait, the type bounds its parameter by it itself, `data Labelled[A: FromText](value: A)
  derives FromPairs`, and the error at the `derives` entry says so.
- **The fields decide which parameters are bounded.** A parameter is bounded by the trait only where
  some field has the trait only if the parameter does. Held outright, or under a type that needs it
  of its argument, as `Option[A]` and `List[A]` do, it is bounded; in no field, or only where another
  type asks nothing of it, it is not. With `data Id[S](n: long) derives JsonEncoder` and `data
  Entry[S, A](id: Id[S], value: A) derives JsonEncoder`, an `Id` encodes whatever `S` is, and an
  `Entry` wherever `A` does. A type that holds itself, or another type that holds it, asks nothing by
  that alone: `data Chain[S]` with `Link(n: int, next: Chain[S])` bounds no parameter. It is the
  derived trait the fields are asked for, also where the hook's bound is another trait, so
  `Labelled`'s `A` is bounded by both. In three cases more is bounded:
  - where a field lacks the derived trait whatever the parameters are, every parameter a field names
    is;
  - a trait that requires another bounds what the type's conformance to that one needs;
  - a type that also implements the trait for one instance of itself, `impl JsonEncoder for
    Id[Draft]` beside `derives JsonEncoder`, bounds every parameter, so that the two hold of
    different types.
- **Static members are derived too.** A template's `static decode` becomes `Order.decode`, called
  through a bound as `A.decode(r)`.

## Absent fields: `Missable`

The core library's `Missable` says what a decoder takes for a field its input leaves out. Every
module sees it without an import, as it sees the core's other traits.

```avin
trait Missable
  static whenMissing -> Option[Self] = None
```

- **`None` is no value**: a decoder reports the absent field as an error naming it. `Some(v)` is
  the value the field takes. The core gives the built-in scalars, `string`, `Array`, `Vector`,
  `List`, `HashMap` and `TreeMap` `None`, and `Option[A]` `Some(None)`, so an absent `Option` field
  is `None`.
- **Every format's decoder trait requires it** and declares no `whenMissing` of its own: `trait
  TomlDecoder: Missable`, and so `CborDecoder`, `MsgpackDecoder` and the JSON package's
  `JsonDecoder`. A type has one method of a name and parameter types, which serves every trait that
  declares it ([impl](/spec/declarations/#impl)), so each type has one answer, which every format
  takes, and any formats can be imported together.
- **A type deriving a decoder keeps the default**, `None`, through the trait's
  [static default](/spec/declarations/#static-members), with nothing more written. A type writes
  its own answer with an impl in its module, and every format's derived decoder takes it:

```avin run
import avin.cbor
import avin.cbor.{CborDecoder, CborEncoder}
import avin.toml
import avin.toml.{TomlDecoder, TomlEncoder}

data Port(number: int) derives TomlEncoder, TomlDecoder, CborEncoder, CborDecoder

impl Missable for Port
  static whenMissing -> Option[Port] = Some(Port(80))

data Server(name: string, port: Port, nick: Option[string]) derives TomlDecoder, CborDecoder

data Named(name: string) derives TomlEncoder, CborEncoder

main()
  val fromToml = toml.decode[Server](toml.encode(Named("web")).get).get
  println(s"${fromToml.port.number} ${fromToml.nick}")
  val fromCbor = cbor.decode[Server](cbor.encode(Named("web"))).get
  println(s"${fromCbor.port.number} ${fromCbor.nick}")
```

```text output
80 None
80 None
```

- **A field's own default comes first**: the field takes its default where it has one, else its
  type's `whenMissing`, else the absence is an error.
- **`whenMissing` is asked only of an absent field.** One written as null, in a format that has a
  null, is what the format's decoder makes of it: `None` for an `Option`, and `Some(None)` for an
  `Option` of an `Option`, whose `None` is the field absent
  ([`avin.cbor`](/spec/system-library/#avincbor)).

## Cost

```avin
data Person(name: string, age: int) derives JsonEncoder
```

The derived `encode` is `Person.walk(self, FieldWriter(out, PERSON))` then `out.endObject()`, and the
walk is `FieldWriter(…).variant(PERSON_0).field[string](NAME, name).field[int](AGE, age)`.

**What holds now.** Every call is direct: the visitor's type is known and each hook is compiled for
one field type, so there is no call through a method table, no lookup by name and no boxing. A shape
is constant data, and what a hook reads of it is a constant in the compiled code:
`shape.variantCount > 1` is `false`, `f.has(JsonOmit)` is `false` and the key is `"name"`. The
visitor costs nothing: `FieldWriter` is data that never
leaves `encode`, so the walk and the hooks are inlined into it and the visitor is kept as its
fields, with no allocation. The compiler's tests hold a derived encoder to exactly this: it
allocates no more than a hand-written one, and calls each field's own method directly. What remains
is the hand-written encoder:

```avin
encode(out: JsonWriter) =
  out.beginObject()
  out.key("name")
  out.string(name)
  out.key("age")
  out.long(long(age))
  out.endObject()
```

The hooks are inlined at `-O0` too, since the compiler inlines them to keep the visitor as its
fields; there are no lookups by name and no boxing either way. A program
that never encodes a `Person` compiles none of the encoder.

## A JSON library

The core of a `json` library written with templates. `JsonWriter` writes text and places the
commas; `JsonReader` is the [JSON package](/spec/json/)'s streaming reader, which
reads events from text in hand or from any `Reader`, one at a time.

```avin
data PathStep
  Key(name: string)
  Index(at: int)

data JsonError(message: string, line: long, column: long, offset: long, path: List[PathStep] = [])

impl JsonError
  inField(name: string) -> JsonError = JsonError(message, line, column, offset, Key(name) :: path)
  atIndex(i: int) -> JsonError = JsonError(message, line, column, offset, Index(i) :: path)

trait JsonEncoder
  encode(out: JsonWriter)

trait JsonDecoder: Missable // a value for a field absent from the input is the core's answer
  static decode(r: JsonReader) -> Result[Self, JsonError]

data JsonKey(name: string) // a field's or variant's name in JSON
impl Annotation for JsonKey
data JsonTag(key: string) // a sum type's discriminator key
impl Annotation for JsonTag
object JsonOmit: Annotation // never written; read only from its default

keyOf(f: FieldShape) -> string = f.annotation[JsonKey]().map(k -> k.name).getOrElse(f.name)
nameOf(v: VariantShape) -> string = v.annotation[JsonKey]().map(k -> k.name).getOrElse(v.name)
tagOf(t: TypeShape) -> string = t.annotation[JsonTag]().map(t -> t.key).getOrElse("type")
```

Instances for the built-in types and collections are written by hand, the path growing at each
element:

```avin
impl JsonEncoder for string
  encode(out: JsonWriter) = out.string(self)

impl JsonDecoder for string
  static decode(r: JsonReader) -> Result[string, JsonError] = r.readString()

impl[A: JsonDecoder] JsonDecoder for Option[A]
  static decode(r: JsonReader) -> Result[Option[A], JsonError] =
    if r.takeNull() then Ok(None) else A.decode(r).map(a -> Some(a))

impl[A: JsonDecoder] JsonDecoder for Vector[A]
  static decode(r: JsonReader) -> Result[Vector[A], JsonError] =
    r.beginArray()?
    val items = Buffer[A]()
    while r.nextElement()?
      items.addOne(A.decode(r).mapErr(e -> e.atIndex(items.length))?)
    Ok(items.toVector)
```

The decoders give no `whenMissing`: each type has the core's [`Missable`](#absent-fields-missable)
answer, `Some(None)` for the `Option` and `None` for the others, which every format shares.

The encoder's derivation. A sum type writes its discriminator first:

```avin
derive JsonEncoder for T
  encode(out: JsonWriter) =
    T.walk(self, FieldWriter(out, T.shape))
    out.endObject()

data FieldWriter(out: JsonWriter, shape: TypeShape)

impl ShapeVisitor for FieldWriter
  variant(v: VariantShape) -> FieldWriter =
    out.beginObject()
    if shape.variantCount > 1
      out.key(tagOf(shape))
      out.string(nameOf(v))
    self

impl FieldWriter
  field[F: JsonEncoder](f: FieldShape, value: F) -> FieldWriter =
    if not f.has(JsonOmit)
      out.key(keyOf(f))
      value.encode(out)
    self
```

The decoder's derivation streams: it reads the discriminator, then each key as it comes, decoding
the value at that field's type, skipping keys it does not know:

```avin
derive JsonDecoder for T
  static decode(r: JsonReader) -> Result[T, JsonError] = T.build(FieldReader(r))

data FieldReader(r: JsonReader)

impl ShapeBuilder[JsonError] for FieldReader
  variant(t: TypeShape) -> Result[int, JsonError] =
    r.beginObject()?
    if t.variantCount == 1 then return Ok(0)
    if r.nextKey()? != Some(tagOf(t))
      return Err(r.error(s"expected \"${tagOf(t)}\" first, naming the variant"))
    val name = r.readString().mapErr(e -> e.inField(tagOf(t)))?
    t.variants.find(v -> nameOf(v) == name) match
      Some(v) -> Ok(v.index)
      None -> Err(r.error(s"unknown variant \"$name\"").inField(tagOf(t)))

  next(v: VariantShape) -> Result[Option[int], JsonError]
    while r.nextKey()? is Some(key)
      if v.fields.find(f -> not f.has(JsonOmit) and keyOf(f) == key) is Some(f) then return Ok(Some(f.index))
      r.skipValue()?
    Ok(None)

  duplicate(f: FieldShape) -> JsonError = r.error(s"duplicate field \"${keyOf(f)}\"")

impl FieldReader
  field[F: JsonDecoder](f: FieldShape) -> Result[F, JsonError] =
    F.decode(r).mapErr(e -> e.inField(keyOf(f)))

  missing[F: JsonDecoder](f: FieldShape) -> Result[F, JsonError] =
    F.whenMissing match
      Some(v) -> Ok(v)
      None -> Err(r.error(s"missing field \"${keyOf(f)}\""))
```

Using it:

```avin
data Address(street: string, city: string) derives JsonEncoder, JsonDecoder

data Person(
    @JsonKey("full_name") name: string,
    age: int,
    home: Option[Address],
    @JsonOmit visits: int = 0
) derives JsonEncoder, JsonDecoder

@JsonTag("kind")
data Shape derives JsonEncoder, JsonDecoder
  @JsonKey("circle") Circle(radius: real)
  @JsonKey("rect") Rect(width: real, height: real)
  Empty
```

`Person("Ada", 36, None)` encodes as `{"full_name":"Ada","age":36,"home":null}`; decoding that, or
the same without `"home"`, gives it back with `visits` at `0`. `Rect(2.0, 3.0)` is
`{"kind":"rect","width":2.0,"height":3.0}`. Decoding `{"full_name":"Ada","age":36,"home":{"street":
1}}` fails with the path `home.street` and the position of the `1`. A discriminator that is not the
object's first key is refused by this decoder; a library that wants to accept it reads that object
into a tree first and decodes from the tree, or has its reader look ahead for the key and come back, as
[`avin.cbor` and `avin.msgpack`](/spec/system-library/#avincbor) do, with nothing new from the
language.

## The built-in derivations

The six traits the core library derives, `Eq`, `Hash`, `Ord`, `Display`, `Debug` and `Enumerable`
(below), are templates in the same mould, each a few lines in the
trait's own file of the core library, compiled for each deriving type as any library's are:

```avin
derive Hash for T
  hash -> long = T.walk(self, hashFrom).h

private data HashFields(h: long)
private val hashFrom = HashFields(0)

impl ShapeVisitor for HashFields
  variant(v: VariantShape) -> HashFields = if v.index == 0 then self else HashFields(long(v.index))

impl HashFields
  field[F: Hash](f: FieldShape, value: F) -> HashFields = HashFields(h *% 31 +% value.hash)

derive Ord for T
  compare(other: T) -> int = T.walkPair(self, other, orderedSoFar).result

private data OrderFields(result: int)
private val orderedSoFar = OrderFields(0)
private val orderedBefore = OrderFields(-1)
private val orderedAfter = OrderFields(1)

impl ShapePairVisitor for OrderFields
  variants(a: VariantShape, b: VariantShape) -> OrderFields =
    if a.index == b.index then self elif a.index < b.index then orderedBefore else orderedAfter

impl OrderFields
  field[F: Ord](f: FieldShape, a: F, b: F) -> OrderFields =
    if result != 0 then return self
    val c = a.compare(b)
    if c == 0 then self elif c < 0 then orderedBefore else orderedAfter

derive Display for T
  display(out: Writer, spec: FormatSpec)
    if spec.width > 0
      val text = StringWriter()
      display(text, FormatSpec())
      out.writeField(text.text, spec)
    else
      T.walk(self, DisplayFields(out))

private data DisplayFields(out: Writer)

impl ShapeVisitor for DisplayFields
  variant(v: VariantShape) -> DisplayFields =
    out.write(v.name)
    self

  finish(v: VariantShape) -> DisplayFields =
    if v.fieldCount > 0 then out.write(")")
    self

impl DisplayFields
  field[F: Display](f: FieldShape, value: F) -> DisplayFields =
    out.write(if f.index == 0 then "(" else ", ")
    value.display(out, FormatSpec())
    self
```

`Eq` is `Ord`'s shape with `equals`, and `Debug` is `Display`'s with `debug`. The visitors of `Eq`
and `Ord` take only a few values, each a module value made at compile time, so comparing allocates
nothing and each step of a comparison compiles to integers, and a derived `compare` is -1, 0 or 1. A derived `Display`'s visitor never leaves the method that makes it, so it
is kept as its field and allocates nothing either. A class without constructor parameters has a variant without fields, so it displays as its bare name, as such a
variant does.

What stays the compiler's is when the templates apply. A class derives `Eq` and `Hash` together,
and `Ord` only beside an `Eq` by the same fields; a data type's `==` and hash stay the language's
own, by value, as they are for tuples, so `derives Eq, Hash` there adds nothing; and the automatic
`Display` and `Debug` of every data type are these templates applied without asking, where a field
missing the hook's bound leaves the type without the trait instead of being an error. A field
missing `Ord`, `Display` or `Debug` where the type derives it is reported before any body is
checked: *`Ranked` cannot derive `Ord`: its field `plain` has type `Plain`, which does not implement
`Ord`*.

### Enumerations

A data type whose variants have no fields is an **enumeration**, and `derives Enumerable` gives it
its variants as values:

```avin
data Color derives Enumerable
  Red
  Green
  Blue

main()
  for c in Color.values
    println(s"${c.ordinal} ${c.name}") // 0 Red, 1 Green, 2 Blue
  println(Color.valueOf("Green")) // Some(Green)
  println(Color.valueOf("green")) // None
```

```avin
trait Enumerable
  static values() -> Vector[Self]
  ordinal() -> int
  name() -> string
  static valueOf(name: string) -> Option[Self]

derive Enumerable for T
  static values() -> Vector[T] = Vector.tabulate(T.shape.variantCount, i -> T.build(ChooseVariant(i)).get)
  ordinal() -> int = T.variantOf(self).index
  name() -> string = T.variantOf(self).name
  static valueOf(name: string) -> Option[T] =
    for v in T.shape.variants
      if v.name == name then return T.build(ChooseVariant(v.index)).ok
    None
```

- **`T.values`** is every variant in declaration order, as a new `Vector` each call.
- **`ordinal`** is the variant's 0-based position in the declaration, an `int`; a derived `Ord`
  orders variants the same way, so `a < b` exactly when `a.ordinal < b.ordinal`.
- **`name`** is the variant's name as declared. It is not its `Display`: an impl of `Display`
  changes what the variant prints, never its name, so `T.valueOf(x.name)` is always `Some(x)`.
- **`T.valueOf(name)`** is the variant of exactly that name, compared byte for byte, so another
  case, surrounding white space and the empty string are `None`. It never traps.
- `ChooseVariant` is the template's builder, which picks the variant at an index and supplies no
  fields, so every build succeeds.

What stays the compiler's is who may derive it: only a data type of no type parameters whose every
variant has no fields, the single-line form included when it has none (`data Marker`). A variant
with fields, a type parameter and a class are each reported at the `derives` entry:
*`Shape` cannot derive `Enumerable`: its variant `Circle` has fields, and an enumeration's values
are variants without fields*; *`Tag` cannot derive `Enumerable`: it has type parameters, and an
enumeration's values are one fixed set of variants*; *`Word` cannot derive `Enumerable`: it is a
class, and an enumeration is a data type whose variants have no fields*. A trait named `Enumerable`
that a program declares with a template of its own follows that template's rules instead. A method
of the type's own named `ordinal`, `name`, `values` or `valueOf` is a second method of that name,
reported as any such pair is.

## What this does not do

- **No code is generated from a library's text.** A template is ordinary Avin, checked once; the
  compiler writes only the walk and the build, whose shape it already knows.
- **No reading of types at run time.** A shape is constant data about one type; nothing looks a type
  up by name or enumerates the program's types. A `FieldType` describes a type and leads to no
  shape: a nested type is described through the walk, at its own type.
- **No compile-time evaluation of library code.** A template cannot reject a misuse of its
  annotations while compiling, such as `@JsonOmit` on a field with no default; that failure shows
  when a value is decoded.
