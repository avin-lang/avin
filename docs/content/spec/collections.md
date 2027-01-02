---
title: Collections
summary: A rich collection library with precise result types from first-order generics, where Iterator is Iterable and arrays are ordinary collections.
weight: 18
---

The standard library's collections are a rich, immutable-by-default family with shared operation
families, written in Avin. Each transformation returns the most precise collection type the caller
can know, and the structure below achieves that with first-order generics alone. The collections
also implement the [standard constructor traits](/spec/generics/#functor-applicative-monad-traverse)
through their own methods, so code generic over any `Monad` takes them unchanged.

## Hierarchy

```text
Iterable[+A]                 iterator(), and the operation families below
├── Iterator[+A]             single-pass; iterator() returns itself
│   └── BufferedIterator[A]  also peek() at the next element
├── Seq[+A]                  ordered, (Int) -> A
│   ├── List[+A]             immutable linked list
│   ├── Vector[+A]           immutable, persistent tree; the default sequence
│   ├── ArraySeq[+A]         immutable, one array; built once, then read
│   ├── Range[A]             immutable arithmetic progression
│   ├── Array[A]             mutable, fixed length, contiguous
│   ├── Buffer[A]            mutable, growable at the end, contiguous
│   ├── Deque[A]             mutable, growable at both ends
│   └── Queue[+A]            immutable first-in, first-out, two lists
├── LazyList[+T]             immutable, elements computed on demand and remembered
├── PriorityQueue[T]         mutable binary heap, greatest first (avin.collections.mutable)
├── Set[A]                   mutable hash set (avin.collections.mutable)
├── LinkedSet[A]             mutable hash set, in insertion order (avin.collections.mutable)
├── TreeSet[A]               mutable sorted set, by Ord (avin.collections.mutable)
├── BitSet                   mutable set of non-negative ints, as bits (avin.collections.mutable)
├── Map[K, V]                mutable hash map (avin.collections.mutable)
├── LinkedMap[K, V]          mutable hash map, in insertion order (avin.collections.mutable)
├── TreeMap[K, V]            mutable sorted map, by Ord (avin.collections.mutable)
├── Set[A]                   immutable sets, (A) -> bool
│   ├── HashSet[A]           by hash; what {a, b} and Set(...) build
│   ├── SeqSet[A]            in insertion order
│   │   └── OrderedSet[A]    by hash, with the order of first insertion
│   └── SortedSet[A]         in order, with the ordered operations
│       ├── TreeSet[A]       sorted by Ord
│       └── BitSet           SortedSet[int] of non-negative ints, as bits
└── Map[K, +V]               immutable maps, (K) -> V
    ├── HashMap[K, +V]       by hash; what {k: v} and Map(...) build
    ├── SeqMap[K, +V]        in insertion order
    │   └── OrderedMap[K, +V]  by hash, with the order of first insertion
    └── SortedMap[K, +V]     in key order, with the ordered operations
        └── TreeMap[K, +V]   sorted by Ord
```

`Set`, `SeqSet`, `SortedSet`, `Map`, `SeqMap` and `SortedMap` are traits; the hash-based, insertion-ordered
and tree collections are the data types that conform to them.

`[]T` is shorthand for `Vector[T]` in any type position (`xs: []int`, `[][]int`); see
[types](/spec/types/).

The mutable `Set`, `Map` and `BitSet` variants live in `avin.collections.mutable`. `Buffer` is the one
growable mutable sequence; code that adds and removes at both ends uses a `Deque`.

**Iterator is Iterable.** Asking an iterator for its iterator returns the same iterator, at its
current position, and traversing it consumes it. Every other collection returns a fresh iterator each
time. Generic code over `Iterable` must therefore not assume it can traverse its input twice. There
is no separate traverse-once supertype.

An iterator is two methods: `hasNext()` says whether an element remains, and `next()` yields it and
moves past it. `next()` on an iterator with nothing left traps. A class of the program's own is
iterable by conforming to `Iterable[A]` and returning an `Iterator[A]` of its own from `iterator()`.

## Operations without higher-kinded types

`Iterable` declares the operation families: transformation (`map`, `flatMap`, `filter`, `collect`,
`zip`), folds and reductions, predicates and searches, grouping and partitioning, and conversions
(`toList`, `toVector`, `toArray()`, `toSet`, `toMap`).

- A transformation on `Iterable` (`map`, `flatMap`, `filter`, `withFilter`, `collect`, `zip`)
  returns `Iterable[B]`, built in iteration order, so a class of the program's own that conforms to
  `Iterable` has every one of them. Each concrete collection keeps its own of the same name and
  parameter types with a more precise result type: `List.map` returns `List[B]`, `Set.map` returns
  `Set[B]`, a sequence's returns a `Vector[B]`, and `Iterator.map` returns a lazy `Iterator[B]`.
- They are added by an impl, so the receiver's static type decides which is called: code that
  knows it has a `List` gets a `List` back, and code that sees only an `Iterable` gets an `Iterable`,
  whatever collection it holds. An impl adding to a trait is passed over where one adding the same
  name and parameter types to a trait requiring it applies, so `Seq`'s `map` is a sequence's, not
  `Iterable`'s.
- A map's `map` and `flatMap` make a map where their function makes pairs, and otherwise answer the
  `Iterable` every collection's would, its results in the map's iteration order:
  `counts.map((word, n) -> Summary(word, n))` is a collection of summaries, and
  `counts.map((word, n) -> (n, word))` a map. The function may take the key and the value or the
  entry as one pair, and a `for` comprehension over a map, guarded or not, chooses the same way by
  what it yields. Every map has this, the sorted, ordered and mutable ones included. The body of a
  lambda decides it: where the overloads a call could choose all give a lambda the same parameter
  types and differ only in the result they need of it, the lambda is checked once with those
  parameters and the call chooses by the type its body gives it
  ([overloads](/spec/declarations/#default-and-named-arguments)).
- Every collection's `flatMap`, and every iterator's, also takes a function answering an `Option`,
  and keeps the values of those that hold one, in a collection of its own kind:
  `words.flatMap(_.toIntOption)` is a vector of the numbers, a list's a list, a set's a set, and a
  map's a map where the options hold pairs. A collection or an iterator of options has `flatten`,
  the values they hold (`[Some(1), None].flatten` is `[1]`). So a `for` comprehension may draw from
  collections and options alike: `for w in words, n in parse(w) yield n` keeps the numbers, guarded
  or not, and an option's `flatMap` of a function answering a collection is a `Vector` of its
  elements, none for `None`, so one drawing from an option and then from a collection yields a
  vector. An option's own `flatMap` of a function answering an option still answers an option. An
  option is not itself an `Iterable`: `toList` or `toVector` makes one where a collection is
  needed.
- `xs.view()` returns a lazy `Iterator`, for pipelines that should not build intermediate
  collections (see [views](#methods-every-iterable-has) below).
- Operations that need something of the elements are added by impls bounding the element type, so
  a collection has them only where its elements do. `mkString` joins elements that have `Display`
  into a string: `mkString(sep = ", ")` separates them, `mkString(start, sep, end)` also brackets
  them, so `[1, 2, 3].mkString()` is `1, 2, 3` and `.mkString("<", "|", ">")` is `<1|2|3>`. Every
  collection and iterator has it, through an impl adding it to `Iterable`, and a map keeps its own,
  whose entries join as `key: value`, the form a displayed map shows. `max` and `min` on every
  collection of `Ord` elements answer the greatest or least, the first of equal ones, and trap when
  it is empty; `maxOption` and `minOption` answer `Some` of it, or `None`. The free functions `max(first, rest*)` and `min(first, rest*)` take one value or more, with a
  [repeated](/spec/declarations/#repeated-parameters) parameter, and answer the greatest or least
  itself: `max(3, 9, 4)` is `9`, `min(x, ys*)` the least of `x` and the elements of `ys`. All of them
  combine the values by the element type's own `max` or `min`, so of reals the answer is NaN when any is.
  `sum` and `product` are added to `Iterable` the same way, so every collection has them, ranges
  and sets included, where its elements have `Add` or `Mul`: they answer the total or the product,
  and the identity (`T.zero`, `T.one`) when empty, so `[1, 2, 3].sum` is `6`, `(1..5).product`
  is `120`, and the `sum` of no `real`s is `0.0` and of no strings is `""`. Overflow traps as `+` does,
  and strings concatenate in `sum` but have no `product`.
  `average` and `averageOption` are added for elements that are
  [`Numeric`](/spec/generics/#bounds): the mean, a `real`, with the elements totalled as `real`s
  through `toReal`, so integers whose sum would overflow their type still average
  (`[i8(127), i8(127)].average` is `127.0`). `average` traps on an empty collection and
  `averageOption` answers `None` for it; `[1, 2, 3, 4].average` is `2.5`.
- `collect(pf)` takes a [`PartialFunction`](/spec/types/#partial-functions) and keeps `pf` of each
  element it is defined at, in order, in the collection `map` would make: `shapes.collect(match
  Circle(r) -> r)` is the radii of the circles. Every collection with `map` has it, and so does
  `Option`. `collectFirst(pf)`, on every `Iterable`, is `Some` of `pf` of the first element it is
  defined at, or `None`, and reaches no element after that one. A `Map` collects its entries as
  pairs into a `Map`.

## Methods every Iterable has

`Iterable` itself gives `head`, `last` and their `Option` forms, which a sequence and a sorted
collection override to reach the end at once, and `foldLeft`, by which every `Iterable[A]` is a
[`Foldable[A]`](/spec/generics/#functor-applicative-monad-traverse) and a list or a vector, overriding
it, walks itself. Impls add the rest to `Iterable`, each written once
over `iterator()`, so every collection has them:
lists, vectors, arrays, buffers, deques, ranges, sets, maps (whose elements are their entries, as
`(key, value)` pairs), the mutable sets and maps, iterators, and a class of the program's own that
conforms to `Iterable`. They visit the elements in iteration order. On an iterator they consume it.
A type with a faster way to answer one keeps its own method of the same name and parameter types,
which is found first wherever the type is known: a list walks itself for `find` and the
rest, a set and a range know at once whether they are empty, a vector is its own `toVector`.
Collections they make are vectors, maps and sets; n is the number of elements.

**A collection's accessors are [parameterless methods](/spec/declarations/#parameterless-methods)**,
read by name with no parentheses, `xs.head`, `xs.size`, `m.keys`, on every collection and through
`Iterable[T]`, `Seq[T]`, `Map[K, V]` and `Set[A]` alike: `head`, `last`, `headOption`, `lastOption`,
`tail`, `init`, `size`, `length`, `knownSize`, `isEmpty`, `nonEmpty`, `min`, `max`, `minOption`,
`maxOption`, `sum`, `product`, `combineAll`, `combineAllOption`, `average`, `averageOption`, `reverse`, `distinct`, `indices`, `flatten`, `transpose`, `unzip`,
`zipWithIndex`, `keys`, `values`, `keySet`, and the conversions to immutable collections `toList`,
`toVector`, `toArraySeq`, `toSet`, `toMap`, `toSortedSet` and `toSortedMap`; so are `sorted`, a
sorted map's or set's `firstKey` and `lastKey`, a mutable tree map's `toTreeMap`, a bit set's
`toBitMask`, and a queue's `front`, `frontOption`, `dequeue`, `dequeueOption` and `toQueue`, since
dequeuing an immutable queue answers the element and the rest. Each answers from the
collection without changing it. **What hands out something to change or to use up keeps its
parentheses**: `iterator()`, `toArray()`, `toBuffer()` and `toDeque()`, each a fresh mutable object, and an
iterator's `next()` and `hasNext()`, a mutable collection's `clear()` and the rest of its changes. A
collection of the program's own declares the accessors it implements the same way, `override length
-> int = …`, since the shape is part of the signature; a public `val` field implements an abstract
one, as in `class Fixed(val length: int): Seq[int]`. An iterator is an `Iterable`, so it has the same
parameterless accessors, and on an iterator they read from it: `it.head` takes one element, and
`it.size` and `it.toVector` use it up.

| Method | Result | Cost |
|---|---|---|
| `isEmpty`, `nonEmpty` | `bool` | O(1) |
| `head`, `last` | `T`, the first and the last in iteration order; trap when empty | `head` O(1); `last` O(n), O(1) on a sequence or a sorted collection |
| `headOption`, `lastOption` | `Option[T]`, `None` when empty | as `head` and `last` |
| `foldLeft(initial, f)` | `B` | O(n) |
| `reduce(f)` | `T`; traps when empty | O(n) |
| `reduceOption(f)` | `Option[T]`, `None` when empty | O(n) |
| `foreach(f)` | `unit` | O(n) |
| `exists(p)`, `forall(p)` | `bool`; stops at the first that decides | O(n) |
| `find(p)` | `Option[T]`, the first that satisfies `p` | O(n) |
| `count(p)` | `int` | O(n) |
| `minBy(key)`, `maxBy(key)` (`K: Ord`) | `T`, the first of equal keys; traps when empty | O(n), `key` once per element |
| `minByOption(key)`, `maxByOption(key)` (`K: Ord`) | `Option[T]`, the first of equal keys | O(n), `key` once per element |
| `min`, `max` (`T: Ord`) | `T`, the first of equal ones; traps when empty | O(n) |
| `minOption`, `maxOption` (`T: Ord`) | `Option[T]`, the first of equal ones | O(n) |
| `sum` (`T: Add`), `product` (`T: Mul`) | `T`; the identity when empty | O(n) |
| `combineAll` (`T: Monoid`) | `T`, the elements [combined](/spec/generics/#semigroup-and-monoid) left to right; `T.empty()` when empty | O(n) combines |
| `combineAllOption` (`T: Semigroup`) | `Option[T]`, the elements combined, or `None` when empty | O(n) combines |
| `foldMap(f)` (`M: Monoid`) | `M`, `f` of each element combined; `M.empty()` when empty | O(n) |
| `average` (`T: Numeric`) | `real`, the mean; traps when empty | O(n) |
| `averageOption` (`T: Numeric`) | `Option[real]`, the mean, or `None` when empty | O(n) |
| `mkString(sep)`, `mkString(start, sep, end)` (`T: Display`) | `string` | O(n) |
| `partition(p)` | `(Vector[T], Vector[T])`: those that satisfy `p`, those that do not; two sets of a set's own kind, two maps of a map's | O(n) |
| `groupBy(key)` | `Map[K, Vector[T]]` | O(n) |
| `groupMap(key, f)` | `Map[K, Vector[V]]` | O(n) |
| `groupMapReduce(key, f, combine)` | `Map[K, V]` | O(n) |
| `toList`, `toVector`, `toArray()`, `toBuffer()`, `toDeque()` | the collection, in order | O(n) |
| `toSet` | `Set[T]` | O(n) |
| `toMap`, on pairs | `Map[K, V]`, a later key's value replacing | O(n) |
| `zipWithIndex` | `Vector[(T, int)]`, positions from 0 | O(n) |
| `collectFirst(pf)` | `Option[B]` | O(n) |
| `scanLeft(initial, f)` | `Vector[B]`: `initial`, then each partial result of `foldLeft(initial, f)`; one more than there are elements | O(n) |
| `tapEach(f)` | `Vector[T]`, the elements, `f` called with each in order before it is answered | O(n) |
| `partitionMap(f)` (`f: (T) -> Either[A, B]`, or `f: (T) -> Result[B, A]`) | `(Vector[A], Vector[B])`: the values of the `Left`s and of the `Right`s, each in order; of a `Result`, the errors of the `Err`s and the values of the `Ok`s | O(n) |
| `span(p)` | `(Vector[T], Vector[T])`: the elements before the first that fails `p`, and the rest; `p` not called after that | O(n) |
| `grouped(size)`, `sliding(size, step = 1)` | `Iterator[Vector[T]]`, an iterator's own `grouped` and `sliding` of the elements; a size or step below 1 traps | O(n) |
| `concat(other)` | `Vector[W]`, the elements then `other`'s, `W` a supertype of both element types | O(n) |
| `flatten`, on a collection of collections | `Vector[T]`, their elements in order | O(n) |
| `view()` | `Iterator[T]`, lazy; see below | O(1) |

Each group of `groupBy` and `groupMap` keeps its elements' order; `groupMapReduce` combines a key's
values in that order, so `words.groupMapReduce(w -> w.take(1), w -> 1, (a, b) -> a + b)` counts the
words by their first letter. The map's own order is its keys' hashes.

```avin
val (small, large) = [5, 12, 3, 40].partition(x -> x < 10)    // [5, 3], [12, 40]
(1..6).groupBy(x -> x rem 3)                                     // {0: [3, 6], 1: [1, 4], 2: [2, 5]}
["b", "a"].zipWithIndex                                      // [("b", 0), ("a", 1)]
```

**An iterator's transformations are lazy.** `Iterator` itself has `map(f)`, `filter(p)`,
`flatMap(f)`, `collect(pf)`, `take(n)`, `drop(n)`, `takeWhile(p)`, `dropWhile(p)`, `zip(other)` with
any collection, and `zipWithIndex`, each answering an iterator that reads its source only as far as
its own `hasNext()` and `next()` ask: `it.map(f).take(2).toVector` calls `f` twice however long `it`
is. `drop(n)` skips when the first element is asked for, `flatMap` calls `f` on an element only once
the collection made of the one before is used up, `zip` ends with the shorter side, and
`zipWithIndex` here is an `Iterator[(T, int)]` rather than a vector. The new iterator shares its
source, which must not then be read on its own. `withFilter(p)` is its `filter(p)`, already lazy, so a
comprehension over an iterator is an iterator, read element by element.

An iterator's own forms of more of the methods are lazy too, found before the ones every `Iterable`
has, which build vectors:

| Method on `Iterator[T]` | Result, an iterator |
|---|---|
| `it ++ other`, `it.concat(other)` | the elements, then `other`'s, whose `iterator()` is asked for only once these are used up; `Iterator[W]`, `W` a supertype of both |
| `scanLeft(initial, f)` | `initial`, then each partial fold, `f` called as each result is read |
| `grouped(size)`, `sliding(size, step = 1)` | `Iterator[Vector[T]]`, windows as a [sequence's](#methods-every-seq-has) are, each read from the source when it is asked for and no element held beyond it; a size or step below 1 traps at the call |
| `distinct`, `distinctBy(key)` | the elements with each one equal to, or whose key equals, an earlier one's left out; `key` once per element read |
| `zipAll(other, thisElement, thatElement)` | pairs as many as the longer side has, the side that has run out filled |
| `padTo(total, element)` | the elements, then copies of `element` up to `total` of them |
| `tapEach(f)` | the elements, `f` called with each as it is read |
| `buffered()` | a `BufferedIterator[T]` of the elements |
| `flatten`, on an iterator of collections | their elements, each collection read when it is reached |

`it.nextOption()` is `Some` of the next element, moving past it, or `None` when none is left, so
`digits.findAllIn(line).nextOption()` is the first match alone.

A `BufferedIterator` is an iterator that can look ahead: `peek()` is the element `next()` would give,
read from the source if it has not been and held until `next()` gives it, and traps when none is left;
`peekOption()` is `Some` of it or `None`. Since each lazy form reads only as far as it is asked, an
endless source works with all of them: `Iterator.from(1).sliding(2).take(3)` reads four elements.

**`object Iterator` makes iterators from a value or a function.** Each is lazy, computing an element
when it is read; an endless one is used through `take`, `takeWhile` and the other methods that stop.

| Function | Elements |
|---|---|
| `Iterator.empty[T]()` | none |
| `Iterator.single(x)` | `x` |
| `Iterator.iterate(start, f)` | `start`, `f(start)`, `f(f(start))`, …, endless, each call of `f` made when its result is read |
| `Iterator.unfold(state, f)` (`f: (S) -> Option[(T, S)]`) | while `f(state)` is `Some((x, next))`, `x`, with `next` the state after it; the first `None` ends it, and `f` is called when another element is asked for |
| `Iterator.continually(element)` | the by-name `element`, evaluated once for each element read, endless |
| `Iterator.from(start)`, `Iterator.from(start, step)` | `start`, `start + step`, …, endless, of any integer type, `step` 1 when left out; an overflowing addition traps only when the element past the type's limit is read |
| `Iterator.fill(count, element)` | `count` values of the by-name `element`, evaluated as each is read |
| `Iterator.tabulate(count, f)` | `f(0)`, …, `f(count - 1)`, each computed when it is read |

`fill` and `tabulate` with a `count` that is not positive give no elements.

```avin
Iterator.unfold((0, 1), p -> Some((p.0, (p.1, p.0 + p.1)))).take(6).toVector   // [0, 1, 1, 2, 3, 5]
Iterator.from(1).map(x -> x * x).takeWhile(x -> x < 50).toVector              // [1, 4, 9, 16, 25, 36, 49]
```

**An iterator counts by being used up.** `size` and `length` on an `Iterator` answer the number of
elements remaining as an `int`, found by reading them all: `hasNext()` is false afterwards and a second
`size` is 0. On an iterator made by `map`, `filter` and the rest, the source is read to its end, and
`f` or `p` is called for each element as in any other traversal. An infinite iterator never returns.

**Every `Iterable` has `size`, `knownSize` and `sizeCompare(n)`.** `size` is the number of
elements as an `int`: by default it counts them by traversing the iterable, so on an iterator it uses
it up, and a collection that holds its count overrides it to answer at once without consuming. A
sequence has `length` and `size`, equal; sets, maps (immutable and mutable), `Vector`, `Array`,
`ArraySeq`, `Buffer`, `Deque`, `Range` and `NumericRange` answer from their own count. `knownSize` is
the count when it is known without traversing and `-1` otherwise: an iterator, a view, a `List` (except
the empty one, which is 0) and a program's own `Iterable` that has not overridden it answer `-1`, and
`size` then counts. Both are overridable members, so the answer through `Iterable[T]` is the
collection's own. `xs.sizeCompare(n)` is negative, zero or positive as the count is less than, equal to
or greater than `n` (`-1`, `0` or `1`), reading at most `n` elements of an iterable whose count is not
known. A class that implements `Iterable` cannot have a member named `size`, `knownSize`,
`sizeCompare` or `holdsElements` (below) of its own other than as an `override`.

**A sequence whose `knownSize` is `-1` is walked, not read by index.** Its length takes a count of its
elements and an element takes the steps to it, so a method of `Seq` that would read by index goes
through its `iterator()` once, or copies the elements into a vector first, and asks for the length
once at most. That is what a `List` gets, and a sequence of the program's own that counts its
elements gets it by writing those two members. A `Queue`, which knows its length, is walked too.

**A view is an iterator.** `xs.view()`, on every collection, is `xs.iterator()` taken as the start of
a lazy pipeline: nothing is computed until the view is read, each element is computed once as it is
read, and no intermediate collection is made. `toVector`, `toList` and the other conversions, or
any method every `Iterable` has, force it. A view is single-pass like any iterator, and it reads its
source as it goes, so a mutable source changed before the view is read is seen changed.

```avin
(1..1000000000).view().filter(isPrime).map(x -> x * x).take(3).toList   // reads up to 5
map.view().filter(e -> e.1 > 0).map(e -> e.0).toVector                     // a map's entries as pairs
```

**A mutable collection changed by the elements of an `Iterable` takes them as they were when the call
began.** That holds for every method of a `Buffer`, a `Deque`, a `PriorityQueue` and the mutable maps
and sets that is given one (`++=`, `--=`, `addAll`, `appendAll`, `prependAll`, `insertAll`,
`patchInPlace`, `enqueue`), so the elements may be computed from the collection itself, however
indirectly: by a view of it, a `withFilter`, a `zip`, or an `Iterable` of the program's own.

```avin run
main()
  val b = Buffer(1, 2, 3)
  b ++= b.view().map(x -> x * 10)
  println(b)
  b.filterInPlace(x -> x * 10 <= b.last)
  println(b)
```

```text output
[1, 2, 3, 10, 20, 30]
[1, 2, 3]
```

Elements that could be computed from the collection are all read
before it changes, into a sequence of their own; an iterator without end is therefore read for ever.
Those of a collection that holds its elements go straight in. `xs.holdsElements` says which `xs` is:
it is `true` for the library's own collections and ranges, and `false` where a function may compute the
elements as they are reached (an iterator, a view, a `LazyList`, a range's `takeWhile`, the result of
`withFilter`) and for a program's own `Iterable` that has not overridden it. A
class whose `iterator()` only steps through what it holds may override it to answer `true`, which
saves the copy. Likewise `filterInPlace(p)` tests every element before it takes any out, so `p` may
read the collection.

## Methods every Seq has

Impls add these to `Seq`, each written once over `length`, `apply(i)` and `iterator()`, so every
sequence has them: lists, vectors, `ArraySeq`s, ranges, arrays, buffers, deques, and a class of the
program's own that conforms to `Seq` by giving `length` and `apply(i)`. Through `Seq[T]` each one
that makes a sequence makes a `Vector`. Each concrete type keeps its own method of the same name and
parameter types where it can answer faster or with its own kind, and that one is found first
wherever the type is known:

- **A list, a vector and an `ArraySeq` answer with their own kind**: `list.takeWhile(p)` is a
  `List`, `vector.drop(2)` a `Vector`, `arraySeq.reverse` an `ArraySeq`. A list shares what it
  can: `drop`, `dropWhile`, `takeRight`, the second half of `splitAt` and `span`, and what follows the
  replaced element in `updated` are its own tails.
- **An array, a buffer and a deque keep their own kind for the element-wise methods**, `map`,
  `flatMap`, `collect`, `filter` and `filterNot`, each a new collection, and answer the structural
  ones with a `Vector`, leaving themselves unchanged. Their in-place operations (`update`,
  `sortInPlace`, `addOne`, `append`, `prepend`, `insert`, `remove`) are their own.
- **A range answers with a `Vector`**, since it holds only a progression, but for the two that test
  its values from the front: `takeWhile` answers a `RangePrefix`, which finds its end as it is read,
  and `dropWhile` a range ([ranges](#ranges)).
- `zip`, `zipAll`, `scanLeft`, `grouped`, `sliding` and `indices` have one form for every sequence.

**A count is held to the sequence**: below zero it is zero and past the length it is the length, so
`take(-1)` and `drop(100)` of three elements are both empty, and `splitAt(50)` is everything and
nothing. **An index range is not**: `slice(from, until)` traps unless `0 <= from <= until <=
length`, as it does on a string and an array, and `updated(i, x)` traps where `xs(i)` would.
`tail` and `init` trap on the empty sequence.

**`intersect` and `diff` count as multisets.** Each occurrence in `other` matches the first
unmatched equal element of the receiver: `[1, 1, 2].intersect([1, 3])` is `[1]` and
`[1, 1, 2].diff([1, 3])` is `[1, 2]`; what is kept stays in the receiver's order. Equality is the
elements' own `==`.

n is the length of the receiver, m of the other operand, and k the count or size asked for. The cost
on a vector is O(log₃₂ n) where it says so; elsewhere a vector, an `ArraySeq`, an array, a buffer, a
deque and a range answer in the same time as a list, which walks from its front.

**Adding an element widens.** Through `Seq[T]` and on a vector, `++`, `:+`, `+:` and `updated` take
the element as a type parameter bounded below by `T`, so a `Vector[Dog]` given a cat answers a
`Vector[Animal]`, and a `Vector[Animal]` that is a vector of dogs given a cat does the same rather
than make a vector of dogs holding a cat. A vector's `toArray()` is a `toArray[W >: T]()` alike, an
array of the type the call asks for.

| Method | Result through `Seq[T]` | Own result | Cost |
|---|---|---|---|
| `map(f)`, `flatMap(f)`, `collect(pf)` | `Vector[U]` | each type's own kind; a range's is a vector | O(n) |
| `filter(p)`, `filterNot(p)` | `Vector[T]` | each type's own kind; a range's is a vector | O(n) |
| `withFilter(p)` | lazy, for a guard | each type's own | O(1) |
| `take(k)`, `drop(k)` | `Vector[T]` | List, Vector, ArraySeq | list O(k); vector O(log n); ArraySeq O(k) for `take`, O(n − k) for `drop`; others O(n) |
| `takeRight(k)`, `dropRight(k)` | `Vector[T]` | List, Vector, ArraySeq | vector O(log n); others O(n) |
| `takeWhile(p)`, `dropWhile(p)` | `Vector[T]` | List, ArraySeq; a vector's is a vector | O(n) |
| `slice(from, until)` | `Vector[T]`; traps out of order | List, Vector, ArraySeq, Array | vector O(log n); others O(n) |
| `splitAt(k)` | `(Vector[T], Vector[T])` | List, Vector, ArraySeq | vector O(log n); others O(n) |
| `span(p)` | `(Vector[T], Vector[T])` | List, ArraySeq; a vector's are vectors | O(n) |
| `tail`, `init` | `Vector[T]`; trap when empty | List, Vector, ArraySeq | list `tail` O(1); vector O(log n); others O(n) |
| `reverse` | `Vector[T]` | List, ArraySeq; a vector's is a vector | O(n) |
| `xs ++ ys` | a collection of its own kind with element `W >: T` (a `Vector[W]` for any other sequence), `ys` any `Iterable[W]` | List (shares a list `ys`), Vector, ArraySeq | vector O(min(n, m)) for another vector; others O(n + m) |
| `xs :+ x`, `x +: xs` | its own kind with element `W`, `x` a `W >: T`; so `(dogs: List[Dog]) :+ cat` is a `List[Animal]` | List, Vector, ArraySeq | list `+:` O(1), `:+` O(n); vector amortized O(1); others O(n) |
| `updated(i, x)` | its own kind with element `W`, `x` a `W >: T`; traps outside | List, Vector, ArraySeq | list O(i); vector O(log n); others O(n) |
| `padTo(total, x)` | `Vector[T]` | List, ArraySeq; a vector's is a vector | O(max(n, total)) |
| `distinct`, `distinctBy(key)` | `Vector[T]`, the first of each | List, ArraySeq; a vector's is a vector | O(n) expected, a hash set |
| `intersect(other)`, `diff(other)` | `Vector[T]`, as multisets | List, ArraySeq; a vector's is a vector | O(n + m) expected, a hash map |
| `indices` | `Range`, `0..<length` | | O(1) after `length` |
| `zip(other)` | `Vector[(T, U)]`, as long as the shorter | | O(min(n, m)) |
| `zipAll(other, thisElement, thatElement)` | `Vector[(T, U)]`, as long as the longer | | O(max(n, m)) |
| `scanLeft(initial, f)` | `Vector[B]`: `initial` and each partial fold, n + 1 | | O(n) |
| `grouped(size)` | `Iterator[Vector[T]]`; the last may be shorter; size < 1 traps | | O(n) |
| `sliding(size, step = 1)` | `Iterator[Vector[T]]`; ends with the first window to reach the last element, which may be shorter; size or step < 1 traps | | O(n) to copy the elements, then O(log n) a window |
| `indexOf(x)`, `indexWhere(p)`, each also `(…, from)` | `int`, the first index at or after `from`; -1 when none | | O(n) |
| `lastIndexOf(x)`, `lastIndexWhere(p)`, each also `(…, end)` | `int`, the last index at or before `end`; -1 when none | | O(n), by `reverseIterator()` |
| `startsWith(prefix)`, `endsWith(suffix)` | `bool` | | O(m), plus `length` for `endsWith` |
| `sameElements(other)` | `bool`: as many, each equal in order | | O(min(n, m)) |
| `corresponds(other, p)` | `bool`: as many, and `p` holds of each pair | | O(min(n, m)) |
| `indexOfSlice(slice, from = 0)` | `int`, the first index at or after `from` where `slice` occurs; -1 when none; an empty `slice` occurs at `from` while `from <= n` | | O(n · m) |
| `lastIndexOfSlice(slice)`, `lastIndexOfSlice(slice, end)` | `int`, the last index at or before `end` where `slice` occurs; -1 when none | | O(n · m) |
| `containsSlice(slice)` | `bool`; the empty slice is in every sequence | | O(n · m) |
| `patch(from, other, replaced)` | `Vector[W]` (`W >: T`): `replaced` elements from `from` taken out and `other` put in; `from` held to `0..n`, `replaced` below 0 is 0 and past the end takes the rest | | O(n + m) |
| `segmentLength(p, from = 0)` | `int`, the run of elements satisfying `p` from `from` (below 0 is 0) | | O(run) |
| `findLast(p)` | `Option[T]`, by `reverseIterator()` | | O(n) |
| `scanRight(initial, f)` | `Vector[B]`: `f(x0, f(x1, … initial))` first, `initial` last, n + 1 | | O(n) |
| `reduceRight(f)`, `reduceRightOption(f)` | `f(x0, f(x1, … f(x(n-2), x(n-1))))`; `reduceRight` traps when empty, the `Option` form answers `None` | | O(n) |
| `inits()`, `tails()` | `Iterator[Vector[T]]`: the n + 1 prefixes (longest first, the empty one last) or suffixes (likewise) | | O(n) to copy the elements, then O(log n) a vector |
| `combinations(k)` | `Iterator[Vector[T]]`: each distinct selection of `k` elements once; `k` of 0 gives `[]` once, `k` below 0 or above n none | | O(k) a step after an O(n) set-up |
| `permutations()` | `Iterator[Vector[T]]`: each distinct order of all the elements once; the empty sequence gives `[]` once | | O(n) a step after an O(n) set-up |
| `search(x)`, `search(x, from, until)` (`T: Ord`) | `SearchResult`: `Found(i)` or `InsertionPoint(i)`, see [sorting](#sorting) | | O(log n) comparisons |
| `searchBy(key, wanted)` | `SearchResult`, the sequence in ascending order of `key` | | O(log n) calls of `key` |
| `traverse(f)` (`f: (T) -> G[B]`, `G` an [applicative](/spec/generics/#functor-applicative-monad-traverse): `Option`, `Result`, `Either`, …), on a List, Vector, ArraySeq or Queue | | `G` of its own kind: `Some`, `Ok` or `Right` of every result, or the first `None`, `Err` or `Left`, `f` not called after it | O(n) |
| `sequence()`, on a List, Vector, ArraySeq or Queue of applicatives' values | | as `traverse(x -> x)`: a `Vector[Option[T]]` becomes an `Option[Vector[T]]` | O(n) |

On a `Seq[Seq[T]]`, `transpose` answers the `Vector[Vector[T]]` of the columns: the first elements of
the rows, then the seconds, and so on. There are no columns for no rows, and rows that are not all as
long as the first trap. On a `Seq[(A, B, C)]`, `unzip3()` answers `(Vector[A], Vector[B], Vector[C])`
as `unzip` answers two.

**`combinations` and `permutations` are distinct by `equals`, and lazy.** Two elements are one where
`==` says so, so `[1, 1, 2].combinations(2)` is `[1, 1]` and `[1, 2]`, and `[1, 1, 2].permutations()`
is `[1, 1, 2]`, `[1, 2, 1]` and `[2, 1, 1]`; the elements need no `Hash` or `Ord`. They come as a
dictionary lists words, the elements ranked by their first appearance in the receiver, and each
vector is made when the iterator is stepped, so the first few of `(1..20).permutations()` cost
nothing for the other twenty factorial. The iterator holds the classes of the elements as they were
when it was made, so a buffer that changes afterwards does not change it. A count is the multiset
formula: `[a, a, b, b, c].permutations()` has 5! / (2! · 2!) = 30.

Each also has `length`, `apply(i)`, `lift(i)` (the element as an `Option`), `head`, `last` and
their `Option` forms read by index, `contains`, `foldRight`, `reverseIterator()`, the sorts
([sorting](#sorting)), `mkString`, `min` and `max`, besides everything an `Iterable` has.

```avin
[1, 2, 3, 4, 5].sliding(3, 2).toVector     // [[1, 2, 3], [3, 4, 5]]
[1, 2, 3, 4, 5].grouped(2).toVector        // [[1, 2], [3, 4], [5]]
(1..4).scanLeft(0, (s, x) -> s + x)        // [0, 1, 3, 6, 10]
(1..3).scanRight(0, (x, s) -> x + s)       // [6, 5, 3, 0]
[1, 2, 3, 1, 2].indexOfSlice([2, 3])         // 1
[1, 2, 3].patch(1, [9, 9, 9], 1)             // [1, 9, 9, 9, 3]
[1, 2, 3].tails().toVector                 // [[1, 2, 3], [2, 3], [3], []]
[[1, 2, 3], [4, 5, 6]].transpose           // [[1, 4], [2, 5], [3, 6]]
val l: List[int] = [1, 2, 3]
val s: Seq[int] = l
l.takeWhile(x -> x < 3)                      // a List: [1, 2]
s.takeWhile(x -> x < 3)                      // a Vector: [1, 2]
[1, 2, 3].zipAll(["a"], 0, "-")              // [(1, "a"), (2, "-"), (3, "-")]
```

## Builders

Every collection type has a **builder**, through one library trait: `List.newBuilder[int]()`,
`Vector.newBuilder[string]()`, `Set.newBuilder[A]()`. A builder takes elements with `addOne(x)` and
`addAll(xs)`, and `result()` hands over the finished collection; the builder is then spent, and using
it again traps until `clear()` empties it to build another. Conversions such as `toList`, collection
literals and most transformations build through builders (a collection may have a quicker way of its
own, as a [list's `map` and `filter`](#list-and-cons) do), and code that assembles a collection
element by element uses one too. The trait is `Builder[-A, +C]`: `addOne(element: A)`,
`addAll(elements: Iterable[A])`, which adds each in turn unless a builder does better,
`result() -> C`, `clear()`, which every builder defines and which leaves a collection already handed
over unchanged, `sizeHint(size: int)`, a hint that about `size` elements are coming, which a builder
over an array uses to make room once and the others ignore, and `knownSize -> int`, the number of
elements a builder holds where it knows it cheaply and -1 otherwise. A collection that a literal can
build implements [`Buildable`](#literals) too, whose static `newBuilder()` makes one with the element
type its type arguments give, as `T.newBuilder()` does for a `T: Buildable[int]`.

A builder is how an immutable collection is built efficiently without being mutable itself. `List`'s
builder appends in constant time and hands back an ordinary immutable `List`, so building a list in
order needs neither a second mutable list type nor a `reverse` at the end:

```avin
squares(n: int) -> List[int]
  val b = List.newBuilder[int]()
  for i in 1..n do b.addOne(i * i)
  b.result()
```

### Building from another collection

Every collection companion, immutable or mutable, has `from(xs)`, which takes any `Iterable` of the
element type and builds the collection from its elements in iteration order: `List.from(1..4)`,
`TreeSet.from(words)`, `HashMap.from(pairs)`, `Array.from(names)`, `BitSet.from(ids)`. The companion
of a trait builds its default kind, as its literals do: `Map.from(pairs)` a `HashMap` typed as a
`Map`, `SortedSet.from(xs)` a `TreeSet`. `LazyList` alone has another `from`, the endless count from a
number, and `xs.toLazyList()` converts instead. A map's `from` takes an `Iterable` of
`(key, value)` pairs, and a later pair's value replaces an earlier one's for the same key (an ordered
map keeps the key at its first place). A set holds an element equal to an earlier one once. Sorted
targets take their input in any order, and `BitSet.from` traps on a negative element. The result's
element type may be wider than the source's where the collection is covariant.

Beside it, `Vector.iterate(start, length, f)` is the vector of `start`, `f(start)`, `f(f(start))` and
so on, `length` of them (`f` is called `length - 1` times, and a length that is not positive gives an
empty vector); `Vector.unfold(state, f)` and `List.unfold(state, f)` repeat `f` from `state` while it
answers `Some((element, next))`, adding each element, and end at its first `None`. Any `Iterable` of
ordered elements has `toSortedSet`, a `TreeSet`, and any `Iterable` of pairs with ordered keys has
`toSortedMap`, a `TreeMap`. Any `Iterable` has `toOrderedSet`, an `OrderedSet` of its elements in the
order each first comes, and any `Iterable` of pairs `toOrderedMap`, an `OrderedMap` of its entries in
the order each key first comes.

## Maps and sets

`Map[K, +V]` and `Set[A]` are traits, the immutable maps and sets: a function over `Map[string, int]`
takes a `HashMap` or a `TreeMap`. A map literal `{"a": 1}`, `Map((k, v), …)`, `Map.empty` and
`Map.newBuilder` make a `HashMap`, typed as a `Map`, and `{1, 2}`, `Set(…)`, `Set.empty` and
`Set.newBuilder` a `HashSet`, typed as a `Set`; `HashMap` and `HashSet` have companions of their own
for a value typed as the hash-based kind.

`HashMap` and `HashSet` find keys by their hash and compare them with `==`. Every type has both, so
any type is a key: strings and tuples by value, `data` values field by field, class instances by
identity unless their class implements `Eq` and `Hash`. Each key's hash is spread over all 64 bits
before it is used, so sequential integers and strings sharing long prefixes do not cluster.

The immutable maps and sets are persistent: `m.updated(k, v)`, `m.removed(k)`, `s.incl(x)` and
`s.excl(x)` return a new collection of the same kind, sharing all but the changed path with the
old one, which is left as it was, even when called through the trait: a `TreeMap` held as a `Map`
answers a `TreeMap`. The same holds for `++`, `--`, `updatedWith`, `filter`, `filterKeys`,
`transform`, `mapValues` and a set's `union`, `intersect` and `diff`. The methods that make keys or
elements of another type, `map`, `collect` and `flatMap`, answer a hash-based collection through the
trait, and the tree collection's own versions answer a tree collection where its type is known. The
hash-based kinds are compressed hash tries 32 ways wide: each node marks in two bitmaps which of
the 32 values of its five bits of the spread hash hold an entry inline and which a subtrie, and keeps
only those, so a lookup in a million keys reads four nodes and an update copies the four on its path.
Keys whose hashes are fully equal share one node and are told apart by `==`. The shape depends only
on the keys present, never on the order they were added, so iteration visits a hash map's entries in
an order fixed by their hashes alone: two hash maps of the same keys iterate alike.

`OrderedMap` and `OrderedSet`, the `SeqMap` and `SeqSet` data types, find keys by hash as the hash-based
kinds do and iterate in the order their keys were first added: `OrderedMap(("b", 1), ("a", 2))` visits
`b` then `a`, whatever the hashes. Updating a key already present replaces its value and keeps its
place; a key removed and added again goes to the end. `keys`, `values`, `keySet`, the
iterators, `display` and `toString` all follow that order, and `reverseIterator()` visits it backwards.
They are persistent like the others: the entries sit in a vector in insertion order, a removed entry
leaving a gap that is dropped, with the keys renumbered, once the gaps outnumber the entries, so a
lookup, an update or a removal takes time in the logarithm of the size (a compaction costs the size,
paid for by the removals that caused it) and the slots never exceed about twice the entries. Equality
ignores the order: an `OrderedMap` equals a `HashMap` or `TreeMap` of the same entries, an
`OrderedSet` equals a `HashSet` of the same elements, and equal ones hash alike. Updates through
`SeqMap` and `SeqSet` answer a `SeqMap` or `SeqSet`; `map`, `collect` and `flatMap` answer hash-based
collections. A literal `{k: v}` or `{a, b}` where one of them is expected builds it in the order written.

A map's values are covariant, so a method that puts a value in takes any supertype of `V`, as
[lower bounds](/spec/generics/#lower-bounds) allow: `updated[W >: V](key, value: W) -> Map[K, W]`,
`++[W >: V]`, `updatedWith[W >: V]` and `getOrElse[W >: V]`. A `Map[string, Cat]` updated with a
`Dog` is a `Map[string, Animal]`.

Two maps are equal when they hold the same keys bound to equal values, and two sets when they hold
the same elements, whatever their kinds, as sequences of different kinds compare: a `HashMap` equals
a `TreeMap` of the same entries, an `OrderedMap` or a mutable `Map` of them too, and a `TreeSet` equals
a mutable `Set` of the same elements, as their own types, through the traits or as `Any`. The two have
one key and value type, or one element type; a map of other types is an error to compare. A mutable
collection is compared as it is when the comparison runs. Equal collections hash alike, whatever
order they were built in.

```avin
var counts = Map.empty[string, int]()
for w in words do counts = counts.updated(w, counts.getOrElse(w, 0) + 1)
for (word, n) in counts do println(s"$word $n")
```

`m(k)` reads a value and traps when the key is absent; `m.get(k)` returns an `Option`, and
`m.getOrElse(k, d)` evaluates `d` only when the key is absent. The trap shows the key as `debug` does,
its first 60 characters where it is longer, `key not found in the map: "Cy"`; a key of a type with no
`Debug` is not shown. A set is a function from elements to
`bool`: `s(x)` is `true` when `x` is an element of `s` and `false` otherwise, `s.contains(x)`. Sets have `union`, `intersect`, `diff` and `subsetOf`, which read
well infix: `odds union evens`. Their symbol forms take any collection: `s ++ xs` is `s` with every
element of `xs` in it and `s -- xs` is `s` without them, an element of `xs` that `s` lacks being
ignored. The `+` and `-` spellings belong to `Add` and `Sub`, so a single element goes in with
`s.incl(x)` and out with `s.excl(x)`.

An immutable map has the same two forms: `m ++ pairs` takes any collection of `(key, value)` pairs,
the last pair for a key winning, and `m -- keys` takes any collection of keys. `m.keys` and
`m.values` are vectors in the map's iteration order, the value at each index belonging to the key at
the same index, and `m.keySet` is the set of the keys; `keysIterator()` and `valuesIterator()` visit
them lazily instead. `m.filter(p)` keeps the entries that pass, as a map of the same kind, whether `p`
takes the key and the value, `m.filter((k, v) -> v > 0)`, or the entry as one pair,
`m.filter(_.1 > 0)`; a mutable map's `filter` does too. `m.filterKeys(p)` keeps the entries whose key
passes, `m.transform((k, v) -> w)` binds each key to a value made from both, and `m.updatedWith(k, f)` calls `f` with `m.get(k)` and
binds `k` to the `Some` it answers or leaves it unbound for `None`, so it adds, replaces or removes.

`m.withDefault(f)` and `m.withDefaultValue(v)` see an immutable map of any kind with a default for
the keys it does not hold: `apply` of an absent key answers `f(key)` (or `v`) where the map's own `apply` traps,
and the default is never stored. Everything else sees only the real entries: `get` answers `None`,
`contains` `false`, `getOrElse` its own default, and `size`, iteration, `keys` and `keySet` are
those of the wrapped map. `updated`, `removed`, `++`, `--`, `updatedWith` and `filter` answer a map
with the same default, and `transform` and `mapValues` the wrapped map's own, with none. The wrapper
is equal to the map it wraps, and to every map of the same entries whatever its default, and hashes
and displays as it does. A default of a supertype of the values makes a map of that type. The
wrapper is sendable where the map it wraps and `v` are, so the function `f` is `@sendable`, using
only sendable values from around it: a default that counts its calls does so through an `Atomic`. A
counter reads `val counts = HashMap.empty[string, int]().withDefaultValue(0)` and then
`counts.updated(w, counts(w) + 1)`.

A mutable map of any kind has both methods too, and each answers a new map of that kind, with the same
entries and the default, which shares nothing with the map it was made from. It is of the same type
as any other, so it goes wherever a `mutable.Map` does, and since `m(k) += 1` reads `m(k)` first, a
counter is `val counts = mutable.Map[string, int]().withDefaultValue(0)` and then `counts(w) += 1`. The
default is never stored, and `get`, `contains`, `getOrElse`, `size`, iteration, equality and hashing see
only the entries. `copy`, `filter`, `filterKeys` and a tree map's ranges of keys keep the default; the
maps that `map`, `mapValues` and `transform` make have none. The function `f` may be any.

**`partition` answers the kinds `filter` answers.** On a set or a map, immutable or mutable, it is a
pair of the receiver's own kind, the elements that satisfy `p` and those that do not, each part in
the order of the whole and `p` called once for each element. A map's `p` takes a key and a value, or
the entry as one pair, as `filter`'s does. It holds through a trait: a `TreeSet` held as a `Set` or a
`SortedSet` answers two tree sets, typed as that trait. A class of the program's own that implements
`Set` or `Map` inherits a `partition` built on `excl` or `removed`, and may override it. Held as an
`Iterable`, a set or a map answers vectors, as every other `Iterable` does.

```avin run
main()
  val marks: Set[int] = TreeSet(40, 75, 90, 62)
  val (passed, failed) = marks.partition(_ >= 60)
  println(passed, failed)
  val stock = OrderedMap(("pear", 3), ("fig", 0), ("plum", 8))
  println(stock.partition((name, count) -> count > 0))
```

```text output
{62, 75, 90}, {40}
({pear: 3, plum: 8}, {fig: 0})
```

`s.subsets()` visits every subset of a set and `s.subsets(k)` those of `k` elements, as
iterators that make each subset only when it is asked for: each is a set of the receiver's kind,
visited by size, the empty set first and the set itself last, and those of one size in the
lexicographic order of their elements' positions in iteration order. A set of `n` elements has `2^n`
subsets and `C(n, k)` of size `k`; `subsets(k)` of a `k` below 0 or above `n` is empty, and the empty
set's `subsets()` is itself alone.

`avin.collections.mutable` holds `Map[K, V]` and `Set[A]`, invariant, updated in place:
`m(k) = v` binds a key, `m(k) += 1` updates its value, and `remove` answers the value removed as an
`Option`. They are open-addressed tables, probed linearly, kept at most two thirds full. A program
importing them alongside the immutable ones renames them:

```avin
import avin.collections.mutable.{Map as MutableMap}

val seen = MutableMap[string, int]()
seen("a") = 1
```

A mutable set or map changes through its compound-assignment methods, which need no `var`: `s += x`,
`s -= x`, `s ++= xs`, `s --= xs`, and for a map `m += (k, v)`, `m -= k`, `m ++= pairs`, `m --= keys`;
removing what is absent is not an error, and `s --= s` empties the set. `filterInPlace(p)` removes what fails `p`, and a map's
`updateWith(k, f)` does what `updatedWith` does, in place, answering the new binding. The methods
that build a collection — `map`, `flatMap`, `filter`, `mapValues`, `transform`, `filterKeys` and a
set's `union`, `intersect` and `diff` — answer a new mutable one; a mutable map's `keys` and
`values` are vector snapshots and its `keySet` an immutable set.

**A mutable `Map` and `Set` keep insertion order.** Iteration visits a mutable map's entries as
`(key, value)` pairs, and a mutable set's elements, in the order their keys were added: a new key
goes last, binding a key already present replaces its value and keeps its place, and a key removed
and bound again goes last. `keys`, `values`, `foreach`, the display, the diagnostic form and every
method that builds a new map or set (`filter`, `mapValues`, `transform`, `copy`, `map`) follow that
order, so what a program prints follows from the program:

```avin
import avin.collections.mutable

val m = mutable.Map[string, int]()
m("b") = 2
m("a") = 1
m("b") = 20
println(m)
```

prints `{b: 20, a: 1}`. A set's `union` keeps the receiver's order and adds the other set's new
elements after it in theirs; `intersect` and `diff` keep the receiver's order. `clear()` forgets the
order with the entries. Two maps or sets with the same entries are equal and hash alike whatever
order they were built in. A mutable map holds its entries in insertion order in arrays, a removed
entry leaving a gap that the next growth squeezes out, with an open-addressed index of positions
that finds a key, so a lookup, an insertion and a removal take amortized constant time.

The immutable `HashMap` and `HashSet` iterate in an order that depends only on the keys' hashes, so
equal maps iterate alike, but not on the order the keys were added; `OrderedMap` and `OrderedSet`
(below) are the immutable ones in insertion order.

`avin.collections.mutable` also holds `LinkedMap[K, V]` and `LinkedSet[A]`, which have everything
`Map` and `Set` have and iterate in insertion order, oldest first, in `keys`, `values`, the
display and every method that builds a collection (which answers a linked one). Binding a key that
is present replaces its value and leaves it in place; `putLast(k, v)` and `moveToEnd(k)` make it the
newest, and a key that was removed and bound again is new. `headOption` and `lastOption` answer
the oldest and newest entry, and `removeFirst()` and `removeLast()` remove and answer one, trapping
when the map is empty, so a least-recently-used cache is a `moveToEnd` on each hit and a
`removeFirst()` when it is full. A set has the same, with `addLast`, `moveToEnd`, `removeFirst()` and
`removeLast()` answering elements. Two linked maps, or sets, are equal when they hold
the same entries, whatever order they were bound in.

Mutable maps and sets, like arrays, compare and hash by their contents at the moment they are
compared; `===` tells two of them apart. Every map and set displays in the shape of its literal,
`{a: 1, b: 2}` and `{1, 2, 3}`, each part in its own `Display`, and its `Debug` uses the parts'
`Debug`, `{"a": 1}`, each where the parts have it; one held as its trait is shown by its own type. An
immutable map has no `mkString` of its own: it joins its entries as the pairs they are,
`{"a": 1}.mkString()` is `(a, 1)`.

## Sorted maps and sets

`SortedMap[K, +V]` and `SortedSet[A]` are traits, a `Map` and a `Set` kept in order, and `TreeMap`
and `TreeSet` conform to them. These keep their keys in the order of `compare`, so a key must be
`Ord`: `TreeSet(Point(1, 2))` is an error naming the bound when `Point` has no order. They are
persistent like the hash-based kinds, an update copying one path, and they are balanced trees, so a
lookup, an update and each ordered operation below take time in the logarithm of the size.
Iteration, `keys`, `values`, `foreach`, `mkString` and the display all visit the keys in
ascending order.

A sorted map is a `Map`, and a sorted set a `Set`, so code over `Map` or `Set` takes either kind. An
update through `SortedMap` or `SortedSet` answers one, so `sorted.updated(k, v).headOption`
type-checks: the sorted traits re-declare `updated`, `removed`, `++`, `--`, `updatedWith`, `filter`,
`filterKeys`, `transform`, `mapValues`, a set's `incl`, `excl`, `union`, `intersect` and `diff` with the sorted
result, and a sorted map's `keySet` is a `SortedSet` (a tree map's a `TreeSet`). A tree
collection's own `map`, `collect` and `flatMap` need the new key to be `Ord` and answer a tree
collection; where two entries make the same key, the later one in key order wins.

The ordered operations, members of `SortedMap` and `SortedSet`, answering a map's entries as
`(key, value)` pairs:

| Operation | Answers |
|---|---|
| `headOption`, `lastOption` | the least and the greatest entry, as an `Option` |
| `head`, `last` | the least and the greatest entry; trap when empty |
| `firstKey`, `lastKey` | the least and the greatest key (of a set, element); trap when empty |
| `minFrom(k)` | the entry with the least key at least `k`, as an `Option`: the first of `rangeFrom(k)` |
| `maxTo(k)` | the entry with the greatest key at most `k`, as an `Option`: the last of `rangeTo(k)` |
| `maxBefore(k)` | the entry with the greatest key less than `k`, as an `Option`: the last of `rangeUntil(k)` |
| `minAfter(k)` | another name for `minFrom(k)`; an entry whose key is `k` itself is answered too |
| `rangeFrom(low)` | the entries whose keys are at least `low` |
| `rangeTo(high)` | the entries whose keys are at most `high` |
| `rangeUntil(high)` | the entries whose keys are less than `high` |
| `range(low, high)` | the entries from `low` until `high`; none when `high` is not greater |
| `iteratorFrom(k)` | the entries whose keys are at least `k`, in ascending order; a map also has `keysIteratorFrom(k)` and `valuesIteratorFrom(k)` |
| `reverseIterator()` | the entries in descending order |

`From` and `To` include the key they are given, in `minFrom` and `maxTo` as in `rangeFrom` and
`rangeTo`; `Until` and `maxBefore` leave it out. The four slices are collections of the same kind, sharing their structure with the original.

```avin
val scores = TreeMap(("cy", 7), ("al", 9), ("bo", 4))
println(scores)                     // {al: 9, bo: 4, cy: 7}
println(scores.range("b", "c"))     // {bo: 4}
println(scores.maxBefore("bz"))     // Some((bo, 4))
println(scores.minFrom("bo"))       // Some((bo, 4))
println(scores.maxTo("bo"))         // Some((bo, 4))
val small: TreeSet[int] = {5, 1, 3}
println(small.rangeUntil(4))        // {1, 3}
println(small.rangeTo(3))           // {1, 3}
```

`TreeMap.empty`, `TreeMap.newBuilder` and `TreeMap((k, v), …)`, and the same for `TreeSet`, make them as
their hash-based counterparts' companions do, and a set or map literal builds one where one is expected.
`SortedMap` and `SortedSet` have the same companions, making tree collections typed as the sorted
traits, and a literal where a `SortedMap` or `SortedSet` is expected builds a tree collection.

**Mutable sorted maps and sets.** `avin.collections.mutable.TreeMap[K: Ord, V]` and `TreeSet[A: Ord]`
are the in-place counterparts, with the whole mutable `Map` and `Set` API (`m(k) = v`, `get`,
`remove`, `getOrElseUpdate`, `updateWith`, `+=`, `-=`, `++=`, `--=`, `filterInPlace`, `copy()`, and
for a set `add`, `union`, `intersect`, `diff`, `subsetOf`) and the ordered operations of the table
above: `headOption`, `lastOption`, `head`, `last`, `firstKey`, `lastKey`, `minFrom`,
`maxTo`, `maxBefore`, `minAfter`, `reverseIterator()` and the four `range` forms. The slices are new mutable collections,
not views. Two operations are their own: `removeFirst()` and `removeLast()` unbind the least or the
greatest key and answer its entry (a set's element), trapping when empty, and `removeFirstOption()` and
`removeLastOption()` answer an `Option` instead. A mutable tree collection holds an immutable `TreeMap`
or `TreeSet` and replaces it at each update, so the cost of every operation is the logarithmic one of
the persistent tree, `toTreeMap` and `toTreeSet()` hand out the current tree in constant time as a
snapshot later updates do not reach. A loop may update the collection it goes over, as
[below](#changing-a-collection-while-a-loop-reads-it). Equality and hash follow the contents, and equal an immutable tree collection's of the same
entries. The two collections of one name are told apart by their modules, the immutable one being
`avin.TreeMap` and the mutable one `avin.collections.mutable.TreeMap`; where both are used, one is
imported under another name, as for `Map` and `Set`.

```avin
import avin.collections.mutable.{TreeMap as MutableTreeMap}

val queue = MutableTreeMap[int, string]()
queue(30) = "c"
queue(10) = "a"
queue(20) = "b"
println(queue.removeFirst()) // (10, a)
println(queue.minFrom(21)) // Some((30, c))
for (k, v) in queue
  queue.remove(k) // the loop still visits both entries
println(queue.isEmpty) // true
```

### Changing a collection while a loop reads it

**A mutable collection may be changed while something walks it.** This holds for `Map`, `Set`,
`LinkedMap`, `LinkedSet`, `TreeMap`, `TreeSet`, `BitSet` and `PriorityQueue` of
`avin.collections.mutable`, and for every walk of one: a `for` loop, `foreach`, an iterator, a view,
and a method that calls the program's function for each entry, as `filter`, `map`, `forall` and
`filterInPlace` do.

- An entry that is there for the whole walk is given exactly once.
- An entry removed before the walk reaches it is not given: what a walk gives is in the collection
  at that moment, with the value it has then.
- An entry added during the walk may be given or not, and at most once. One removed and added again
  counts as added, and so does one that `moveToEnd`, `putLast` or `addLast` moves.
- The walk does not trap, and it ends, also where each step adds an entry.

```avin
import avin.collections.mutable

val m = mutable.Map((1, "a"), (2, "b"), (3, "c"))
for (k, v) in m
  println(s"$k $v")
  if k == 1 then m.remove(2)
```

prints `1 a` and `3 c`. An iterator asked for `next()` when nothing is left traps as any iterator
does, so a program that steps one by hand asks `hasNext()` after its last change. `keys` and `values`
are vectors made at once, which later changes do not reach, and so are `toMap`, `toSet`, `toTreeMap`
and the like. `==` and the hash of a mutable tree map or set are those of the entries it has when they
begin.

A `Buffer` and a `Deque` are walked by position: a walk gives the element at 0, then the one at 1, as
they are when it gets there, up to the length at that moment. Replacing, adding at the end and
taking off the end are therefore as above, except that a loop that adds an element at each step does
not end. Putting in or taking out an element before the walk's place moves the ones after it, so the
walk gives one of them again or passes one over. A walk backwards goes on from the last element there
is. `filterInPlace` and `mapInPlace` of the two trap where their function changes the length (see
[Buffer](#buffer)), and a sort whose comparison or key adds or takes out elements leaves the
collection as the function left it, not sorted.

### Bit sets

`BitSet` is an immutable `SortedSet[int]` that holds its elements as bits: element `e` is bit `e rem 64`
of word `e / 64`. Membership takes constant time, `union`, `intersect`, `diff`, `symmetricDiff` and
`subsetOf` work a word, 64 elements, at a time, and it takes a word for each 64 of its greatest
element, so it suits a dense run of small numbers rather than a few large ones. It has every
operation of a `SortedSet`, and an update answers a `BitSet` that copies the words it changes and
leaves the old set as it was. It is equal to any set of the same elements, a `TreeSet` or a `HashSet`
included, and hashes as they do. `BitSet(3, 1, 2)`, `BitSet.empty()` and `BitSet.newBuilder()` make
one.

A negative number is not an element of any `BitSet`. `contains` of one answers `false` and `excl` of
one leaves the set as it was, but anything that would put one in traps: `incl`, `++`, `BitSet(…)`
and the builder. `minFrom`, `maxTo`, `maxBefore` and the four slices take any `int`, so `rangeFrom(-5)` is
the whole set.

`toBitMask` answers the words as a `Vector[long]`, the lowest element in bit 0 of the first, with no
empty word at the end (so the empty set's is `[]`), and `BitSet.fromBitMask(words)` is its inverse,
accepting empty words at the end.

```avin
val s = BitSet(1, 3, 64)
println(s.toBitMask)                  // [10, 1]
println(BitSet.fromBitMask([10, 1]))    // {1, 3, 64}
println(s.rangeFrom(2))                 // {3, 64}
```

`avin.collections.mutable.BitSet` is the same set changed in place. `add(x)` and `remove(x)` answer
whether the set changed, `+=`, `-=`, `++=` and `--=` need no `var`, `addAll(xs)` and `filterInPlace(p)`
are as the mutable `Set`'s, and the in-place algebra `unionInPlace(other)`, `intersectInPlace(other)`,
`diffInPlace(other)` and `symmetricDiffInPlace(other)` takes another mutable bit set. `union`,
`intersect`, `diff` and `symmetricDiff` answer new mutable bit sets, `toSet` an immutable `BitSet`
and `BitSet.fromBitMask(words)` builds one from words. A negative element is refused as above, `add`
trapping and `contains` and `remove` answering `false`. Iteration is in
ascending order, and a loop may
[change the set](#changing-a-collection-while-a-loop-reads-it). Like the other mutable collections it compares and hashes by its
contents, and an equal immutable set hashes alike.

## Indexing and callable sequences

A `Seq[A]` is a function from index to element: `xs(i)` reads an element. Mutable sequences assign
with `xs(i) = v`. An index out of bounds traps; `xs.lift(i)` returns an `Option`. Square brackets
never index; they are for types and literals.

## Collections as functions

A sequence, a set and a map are each a function, by subtyping: a [function type](/spec/types/#function-types)
is among their parents, and their `apply` is what a call of one as a function runs.

| Collection | Is a | `c(x)` is |
|---|---|---|
| `Seq[T]`: every list, vector, `ArraySeq`, range, array, buffer and deque | `(int) -> T` | the element at index `x`, trapping outside the sequence |
| `Set[A]`, immutable and mutable | `(A) -> bool` | whether `x` is an element |
| `Map[K, V]`, immutable and mutable | `(K) -> V` | the value bound to `x`, trapping when there is none |

So a collection is passed, stored and called wherever its function type is expected, with no
conversion, and a lambda of the same type may stand beside it:

```avin
val words = ["zero", "one", "two"]
(0..<2).map(words)                 // [zero, one]
val allowed = Set[string]().incl("one")
words.filter(allowed)                // [one]
val table = Map[string, int]().updated("one", 1)
["one", "one"].map(table)            // [1, 1]
val fs: Vector[(int) -> string] = [words, i -> s"#$i"]
```

Variance holds through the function type: a `Vector[Dog]` is an `(int) -> Animal`, since `Seq` is
covariant in its element and a function in its result, and a `Map[string, Dog]` is a
`(string) -> Animal`. A set's element type and a map's key type are its own, so a `Set[int]` is no
`(string) -> bool`. A `Range` is a `Seq[int]`, so it is an `(int) -> int`: `(0..<100 by 5)(3)` is
`15`.

## Array

`Array[T]` is an ordinary invariant collection class, implementing `Seq[T]`. It is a contiguous,
fixed-length, mutable buffer whose value elements are stored unboxed, so `Array[int]` holds `int`s and
`Array[Point]` holds `Point`s inline. It can be created in generic code (`Array.fill(n, x)`), compares
by contents, displays its contents, and has identity.

Avin has no null reference, so an array never holds an element that is not yet a value. Every array
is made with each element set:

```avin
val zeros = Array.fill(8, 0) // eight 0s; the value is evaluated once and shared
val squares = Array.tabulate(5, i -> i * i)
val none = Array.empty[string]()
val given = Array(1, 2, 3) // the elements listed
```

**Naming a collection and listing its elements** makes one of it: `Array(1, 2, 3)`, `Vector("a", "b")`,
`List(1, 2)`, `Buffer(4)`, `Deque(1, 2)`, `Queue(1, 2)`, `ArraySeq(1, 2)`, `LazyList(1, 2)`,
`Set(1, 2)` and every other sequence and set of the library, the mutable and sorted ones too (`HashSet`, `SortedSet`, `OrderedSet`, `LinkedSet`,
mutable `Set` and `TreeSet`, `BitSet`, `PriorityQueue`). It is the companion's `apply` taking its
elements as a [repeated parameter](/spec/declarations/#repeated-parameters), so the element type is
inferred from the elements as for any call (`Array(1, 2.5)` is an `Array[real]`, and elements of two
types that no widening joins are an error), or comes from the expected type
(`val xs: Array[long] = Array(1, 2)`) or from type arguments written at the call
(`Array[long](1, 2)`); `Array()` with none of them is an error, as is any call whose element type
cannot be inferred. `Array(xs*)` makes an array of the elements of `xs`, and a set made so holds each
equal element once. A map is never made this way: it is written `{"k": 7}`, and `Map("k" -> 7)` is
refused.

`List`, `Vector` and `ArraySeq` have the same two companions, with the same shapes:
`Vector.tabulate(n, f)` calls `f` with `0..<n` in order, and `Vector.fill(n, element)` takes
`element` by name and evaluates it once for each position, so `List.fill(3, Counter(0))` holds three
distinct objects (an `Array`'s `fill` shares one value). A length that is not positive gives an empty
collection, whichever collection's `fill` or `tabulate` it is, `Array`'s, `LazyList`'s and
`Iterator`'s too, and calls nothing: `tabulate(n, f)` has an element for each number of `0..<n`, and
that range is empty.

An array changes in place with `reverseInPlace()`, `mapInPlace(f)` (`f` of each element, in index
order, of the element type), `fillInPlace(x)` (every element the one value `x`, as `Array.fill`
shares it) and `copyTo(dest, at, from = 0, count = length - from)`, which copies `count` elements
from index `from` into `dest` from index `at`. A range outside either array traps at the call. `dest`
may be the array itself with the ranges overlapping, in either direction: the elements land as they
were before the call.

`Array[int]()` is an empty array. `xs.length` is the length, which never changes; `xs.slice(from, until)`
and `xs.copy()` make new arrays; `xs.lift(i)` is an `Option`. `xs(i) += 1`, `xs(i) := v` and `xs(i)++`
work as they do on a variable, evaluating `xs` and `i` once. Because a call with untyped arguments
before `=` assigns an element, a local function's declaration always types its parameters or has
none: `f(x) = 1` is the assignment `f.update(x, 1)`.

## List and cons

`List[A]` is an immutable singly linked list, the collection for recursive code. `x :: xs` makes a
new list with `x` in front of `xs`, sharing `xs`, in constant time. The same spelling takes a list
apart in a pattern, and `[]` is the empty list:

```avin
sum(xs: List[int]) -> int = xs match
  [] -> 0
  head :: tail -> head + sum(tail)

pairs[A](xs: List[A]) -> List[(A, A)] = xs match
  a :: b :: rest -> (a, b) :: pairs(rest)
  _ -> []
```

`::` needs a `List` on its right, so a literal there is built as one: in `1 :: 2 :: []`, the `[]` is
the empty `List[int]`. `xs(i)` on a list takes time proportional to `i`; code that indexes wants a
`Vector`.

`List` is a `data` type of the core library with two variants, `Cons(first: T, rest: List[T])` and
`Nil`; `x :: xs` is `Cons(x, xs)` and `[]` is `Nil`. `::`, `[]` built as a list, and list patterns
always mean the core library's `List`, even where a program declares its own `List`, `Cons` or
`Nil`. The element type of `x :: xs` is inferred as a call of `Cons` infers it, so a `Cat` goes in
front of a `List[Dog]` where a `List[Animal]` is expected.

Every operation on a list loops over it rather than recursing, so a list of any length is traversed,
transformed, compared and hashed without deepening the stack; a method that yields a list in order,
such as `map` or `filter`, builds it reversed and turns it around. `head`, `tail` and `last`
trap on the empty list, and `headOption` and `lift(i)` return an `Option`. Lists compare and hash by
their contents, and order element by element when their elements are ordered, a list ordering
before every longer list it begins.

## LazyList

`LazyList[+T]` is an immutable list whose elements are computed when they are first needed and then
kept. It is a chain of cells, each empty or an element with the lazy list of the rest; a cell is
evaluated the first time something reads it, **at most once**, and every later read, through the
same list, a list made from it or another iterator over it, gives the cell kept. So a lazy list may
be endless, and may be defined by reference to itself:

```avin
sieve(s: LazyList[int]) -> LazyList[int] =
  s.head #:: sieve(s.tail.filter(_ rem s.head != 0))

val primes = sieve(LazyList.from(2))

primes.take(5).toVector // [2, 3, 5, 7, 11]
primes(99) // 541, the hundredth prime

lazy val fibs: LazyList[long] = 0 #:: 1 #:: fibs.zip(fibs.tail).map((a, b) -> a + b)

fibs(90) // 2880067194370816120
```

**Making one.** `LazyList.empty[T]()` is the empty list. `head #:: tail` is a list of `head` and then
`tail`, which is taken [by name](/spec/by-name/): it is evaluated when the list's second cell is first
read, once, and not at all if that cell never is; `head` is evaluated where it is written. `#::`
groups to the right, so `0 #:: 1 #:: rest` is `0 #:: (1 #:: rest)`, and binds as `::` does, more
loosely than arithmetic: `n + 1 #:: rest` puts `n + 1` in front. It is the companion's
[operator](/spec/operators-and-control-flow/#a-right-operand-taken-by-name) `LazyList.#::(head,
tail)`, the same as `LazyList.cons(head, tail)`. `x +: xs` puts `x` in front of a list already made,
evaluating `xs` at once. The companion's makers have `Iterator`'s names and argument orders, and evaluate
nothing when called: `from(start)` and `from(start, step)` over any integer type (an addition that
overflows traps only when the cell past the greatest value is read), `iterate(start, f)`,
`unfold(state, f)`, `continually(element)` (by name, evaluated once per cell), `fill(count, element)`
and `tabulate(count, f)`. `xs.toLazyList()` on every `Iterable` reads one iterator of it as the cells
are first read; made from an iterator, the list takes the iterator over.

**Lazy methods** evaluate nothing when called; each makes a list whose cells read the source's cells
as they are themselves read: `map`, `filter`, `filterNot`, `take`, `drop`, `takeWhile`, `dropWhile`,
`zip` (with another lazy list or any collection), `zipWithIndex`, `flatMap` (`f` yielding any
`Iterable`, read through its iterator, or an `Option`) and `++`, whose right operand is by name and
evaluated only when the cell after the left's last is first read. `take(n)` never reads the cell after
its `n`th; `takeWhile` reads the element that ends it and nothing after.

So are these, which on other collections make vectors:

| Method on `LazyList[T]` | Result |
|---|---|
| `scanLeft(initial, f)` | `LazyList[B]`: `initial`, whose cell reads nothing of the source, then each partial fold, one call of `f` a cell |
| `collect(pf)` | `LazyList[B]`: `pf` of each element it is defined at |
| `withFilter(p)` | `filter(p)`, so a guarded comprehension over a lazy list is a lazy list |
| `tapEach(f)` | `LazyList[T]`: the elements, `f` called with each when its cell is first read, and not again |
| `concat(other)` | `LazyList[W]`: the elements, then those of any collection, whose iterator is asked for when they are reached |
| `partition(p)`, `partitionMap(f)` | two lazy lists; the function is called once for each element, when either list first needs to know |
| `span(p)` | two lazy lists, the elements before the first that fails `p`, and the rest; `p` is called once for each element and not after it first fails |

`LazyList.from(1).scanLeft(0, _ + _).take(4).toList` is `[0, 1, 3, 6]`. `grouped` and `sliding` are
iterators, as on every collection, that read the list as they are read. `flatten` makes a vector and
so forces the list; `flatMap(xs -> xs)` joins a lazy list of collections, or of options, lazily.

**Forcing methods** evaluate the cells they need: `head`, `tail` and `headOption` the first
cell, `isEmpty` and `nonEmpty` the first cell, `apply(i)` and `lift(i)` the cells up to `i` (none
for a negative index), and `length`, `force()` and every method an `Iterable` has (`toVector`,
`foldLeft`, `foreach`, `mkString`, `sum` and the rest) all of them; on an endless list such a method
does not return. `head`, `tail` and an index out of range trap. `isEvaluated()` says whether the
first cell has been evaluated, evaluating nothing, and `knownSize` is 0 only for a list already seen
to be empty.

**Depth.** Every method that reads many cells reads them in a loop, and so does `filter`,
`dropWhile`, `drop` or `flatMap` skipping any number of elements to reach the next, so a list of
millions of cells is walked, counted and converted without deepening the stack. Only a pipeline adds
depth: one frame per stage when a cell of its last stage is first read.

**Memory.** Once a cell is evaluated, the expression that computed it is dropped along with
everything it captured, so a list holds its evaluated elements and the expressions of the cells not
yet evaluated. A list whose head nothing holds is collected cell by cell as a `for` loop or an
iterator walks it; a method called on a list holds that list for the length of the call.

**Threads.** A lazy list is not [sendable](/spec/threads/): the cells not yet evaluated are functions
that may hold anything, so a thread's body may not reach one, and each list belongs to the thread
that made it. A cell is evaluated once, as a [`lazy val`](/spec/declarations/#initialization) is
initialized (without a lock, since only one thread reaches it), and a cell whose evaluation reads that same cell (an empty list joined to itself,
`lazy val e: LazyList[int] = LazyList.empty[int]() ++ e`) traps at that read:
``avin: trap: a LazyList cell is read while it is being evaluated``.

A list that refers to itself is a `lazy val`, at module level, in a class or in a block: a module-level `val`
initializes before `main` and may not need its own value at all, even inside a delayed expression,
so `val fibs = 0 #:: fibs` is an error naming `fibs` as needed by its own initializer.

**Display.** A lazy list's `Display` and `Debug` show the elements evaluated so far, in brackets,
and evaluate nothing: `[0, 1, 4, 9]` when every cell has been evaluated, `[0, 1, …]` when the cell
after 1 has not, `[…]` when nothing has. A list that goes round, its last cell followed by an earlier
one, is shown with each element once and then `↻` in place of the elements that come again:

```avin
lazy val ones: LazyList[int] = 1 #:: ones
lazy val turns: LazyList[string] = "left" #:: "right" #:: turns

println(ones)                         // […]
println(ones.take(3).toList)          // [1, 1, 1]
println(ones)                         // [1, ↻]
println(turns.take(3).toList)         // [left, right, left]
println(turns.tail)                   // [right, left, ↻]
```

The mark comes once the whole circle has been evaluated; until then the end is `…`, as in any other
list. Elements before the circle are shown first: 0 and then 1 and 2 for ever is `[0, 1, 2, ↻]`. A
list made from a circle, `ones.map(f)`, has new cells for ever and does not go round.

**Equality.** Two lazy lists are equal when they have the same elements in the same order. Comparing
them evaluates the cells of both up to the first difference or the end of one, so comparing equal
lists forces both whole, and comparing two endless lists that never differ does not finish. A list
is equal to itself at once, evaluating nothing, and two lists that come to share a tail,
`(1 +: xs) == (1 +: xs)`, are equal evaluating no more than its first cell. So two lists that go
round one circle are equal once both are at the same cell of it, `ones == ones.tail`; two circles made
apart that never differ are compared for ever, like any two endless lists. Equal lists hash alike, and
a hash forces the whole list, so the hash of a circle does not end.

`LazyList` is an `Iterable` and not a `Seq`, and `::` and list patterns are `List`'s: there is no
`head #:: tail` pattern, since a pattern names an extractor by a word and only `::` is written between
its parts. A lazy list is taken apart with `headOption` and `tail`, or with `head` after
`isEmpty`.

## Sequence patterns

A sequence is taken apart with the same brackets that build it. `[]` matches an empty sequence, and
`[a, b, c]` matches a sequence of exactly three elements, binding or testing each one; this works on
any `Seq` — `List`, `Vector`, `Array`, `Buffer`. On a `List`, `[a, b]` means `a :: b :: []`, and the
two forms mix: `a :: [b, c]` matches a list of exactly three elements. `::` patterns themselves are
for lists only, since splitting off a head is what a list does in constant time.

```avin
describe(xs: Vector[string]) -> string = xs match
  [] -> "nobody"
  [one] -> one
  [first, second] -> s"$first and $second"
  _ -> s"${xs(0)} and ${xs.length - 1} others"
```

The last part may be `rest*`, or `_*` where the rest is not used: the pattern then matches a
sequence of at least the elements before it, and `rest` is bound to the elements after them. On a
`List` that is the tail, so `[first, rest*]` is `first :: rest`; on any other sequence it is what
`drop(n)` answers, a `Vector`. That is the one rule, `n` being the elements before `rest*`, and it
holds where `n` is 0: `[rest*]` alone matches every sequence and binds what `drop(0)` answers, the
list itself on a list, and a `Vector` of the elements on a range, an array, a buffer or a deque,
made when the pattern matches.

```avin
total(xs: List[int]) -> int = xs match
  [] -> 0
  [head, tail*] -> head + total(tail)

firstTwo(xs: Vector[string]) -> string = xs match
  [a, b, _*] -> s"$a and $b"
  _ -> "fewer than two"
```

For exhaustiveness, a sequence pattern covers its own length, and one ending in a rest covers
every length from its own on, on a sequence of any type. So `[]` together with `[head, tail*]`
covers every sequence, as `[]` with `head :: tail` covers every `List`; fixed-length patterns cover
only their lengths, so a match that uses only them needs a catch-all. A match that leaves lengths
out names one, such as `[_, _, _*]` for every length from two on.

## Literals

| Literal | Value with no other expected type |
| --- | --- |
| `[1, 2, 3]`, `[]` | Immutable `Vector` |
| `{1, 2, 3}`, `{}` | Immutable `Set` |
| `{"a": 1, "b": 2}` | Immutable `Map` |
| `{a: 1, b: 2}` | The same map; a bare identifier directly before `:` is a string key |
| `Map.empty[string, int]()` | Empty `Map` |

A bare key is a string even where a variable has its name: with `val item = "tea"`, `{item: 4}` is
`{"item": 4}`. There the literal is warned of, since a reader cannot tell which was meant; write
`{"item": 4}` for the string, or `{(item): 4}` for the variable's value, neither of which warns.
Nor does `{item: item}`, which gives the entry named `item` the variable's value.

**A literal builds the collection its expected type asks for.** With no expected collection type,
or one the default satisfies (`Seq[int]`, `Iterable[int]`), a sequence literal is a `Vector`, a set
literal a `Set` and a map literal a `Map`. When the expected type is another collection — from an
annotation, a parameter or a field — the literal builds that one instead:

```avin
val xs = [1, 2, 3] // Vector[int]
val queue: Buffer[int] = [1, 2, 3] // growable and mutable
val header: Array[byte] = [0x89, 0x50, 0x4e, 0x47]
val stack: List[string] = []
val seen: mutable.Set[int] = {}
```

A literal is built with its collection's [builder](#builders): sequence types (`List`, `Vector`,
`Array`, `Buffer`, `Deque`) from sequence literals, set types from set literals and map types from
map literals, the mutable `Set` and `Map` of `avin.collections.mutable` and `TreeSet` and `TreeMap`
included. Each is built only by the literal of its own shape: `[1, 2]` where a `Set` is expected is
an error, as `{1, 2}` is where a `Vector` is; `{}` is the empty set or the empty map, whichever is
expected. A collection is built by a literal through the core trait `Buildable[A]`, whose one member,
`static newBuilder() -> Builder[A, Self]`, makes the builder; every library collection with a builder
implements it (all but `LazyList`, which is never built eagerly; `LazyList(1, 2)` makes one), and a
program's collection joins by an impl in the module of the type or of the trait:

```avin
impl[T] Buildable[T] for Stack[T]
  static newBuilder() -> StackBuilder[T] = StackBuilder()
```

Such a type is built by a sequence or set literal wherever it is expected, and by a map literal when
its builder takes `(key, value)` pairs, each entry given to it as one; so is a type parameter bounded
by the trait, `make[C: Buildable[int]]() -> C = [1, 2, 3]`. The conformance is the expected type's
own: a `TreeSet` is built by `TreeSet`'s, never by the one of `SortedSet`, a trait it implements,
while a `SortedSet`, `Set` or `Map` expected is built by the trait type's own conformance, which
makes its default kind (`{}` where a `Map` is expected is the empty `HashMap`). An impl for one
instance of a generic type, `impl Buildable[int] for Count[int]`, builds that instance and no other. A
method named `newBuilder` in a companion object builds no literal, and an expected collection that
is not `Buildable` and not an instance of the default (`Vector`, `Set` or `Map`) is an error naming
the trait: `val c: Count[string] = [1]` is one. A companion's `apply`, `Deque(1, 2, 3)`, is an
ordinary method taking a repeated parameter, whose `Vector` is built through `Vector`'s own
conformance, as a literal is. The
elements take their types from the expected element type when there is one (`Array[byte]` makes
each literal a `byte`), and otherwise from the elements themselves, which agree on a type as the
branches of an `if` do: `[dog, cat]` is a `Vector[Animal]`, and `[1, "two"]` is an error. A number
literal among them takes the type the others decide, wherever it is written
([generics](/spec/generics/#inference)): `[long(1), 2]` and `[2, long(1)]` are `Vector[long]`, and
`[1.5, 2]` is a `Vector[real]`. So does a number literal in a literal given as an argument, from
what the receiver and the other arguments decide of its parameter, an overloaded method's included:
with `v: Vector[long]`, `v ++ [400]` and `v ++ [5_000_000_000]` are `Vector[long]`, `l ++ List(400)`
on a `List[long]` is a `List[long]`, and beside a `Vector[BigInt]` or a `Vector` of a type that
[takes integers](/spec/types/#integers-meet-a-type-that-takes-them) the literal's numbers are that
type's values; `v ++ ["a"]` is still an error. The collection is decided the same way whatever the
elements are: with `s: List[string]`, `same(s, ["a"])`, `same(["a"], s)` and `same(s, [])` give
`same[T](a: T, b: T)` a `List[string]`, and so does `if c then s else ["a"]`; `assertEq(t, {})` with
`t: TreeSet[int]` compares two `TreeSet[int]`s, and `x.getOrElse({})` with
`x: Option[TreeSet[int]]` is a `TreeSet[int]`. The elements still join, so a literal of cats beside a
`List[Dog]` makes a `List[Animal]`. The literal may stand anywhere inside the value: with `held: Option[List[string]]`, `same(held, Some(["b"]))` and
`same(Some(["b"]), held)` build a `List` inside the `Some`, as a literal in a tuple, a data
constructor's or a generic function's argument does, however deep. Among the elements of another
literal the same holds, so `[["a"], s]` is a `Vector[List[string]]`. It may be a branch of an `if`
or a block's value there, an arm of a `match`, or the body of one clause of a function whose result
is not declared, written before or after the value that decides it: an arm `false -> ["b"]` beside an arm
`true -> s` yields a `List[string]`, and so does `Some(x) -> [x, x]` beside `None -> s`. Where only part
of the element type is decided, the rest is the elements' join: beside a `List[(Dog, long)]`,
`[(cat, x), (puppy, x)]` is a `List[(Animal, long)]`, and an element missing the decided part,
`(cat, "x")`, is an error. A mutable collection's element type is decided whole, so beside a
`Buffer[(Dog, long)]` that cat is an error. A map
literal's keys agree on one type and its values on another, so `{a: dog, b: cat}` is a
`Map[string, Animal]`. A literal in braces is all elements or all entries; `{1, b: 2}` is an
error. Set and map literals nest inside one another and inside sequence literals, and like them may
spread over lines, a trailing comma allowed. An empty literal, `[]` or `{}`, or a literal holding
one anywhere among its parts, joined with values of a collection type takes its type from them
where nothing useful is expected of the join (nothing, or `Any`): among the elements of a literal,
the keys or the values of a map literal, the branches of an `if` and the arms of a `match`, it is
checked after the others and against the type they agree on. So `[{1: [2]}, {}]` is a
`Vector[Map[int, Vector[int]]]`, `if c then {1: [2]} else {}` a `Map[int, Vector[int]]`, and
`[{1: {}}, {2: {3: "x"}}]` a vector of `Map[int, Map[int, string]]`; `{}` beside a set is the empty
set, and beside a sequence, which a set literal cannot build, it is still a set. An empty literal
with nothing else to say what it holds takes its type from a later use, as `None` does. Where no
use gives one, `[]` is a `Vector[Nothing]`, as `None` is an `Option[Nothing]`; `{}`, whose type
argument is invariant, is an error asking for an annotation, and so `if c then {} else {}` and
`[{}, {}]` are errors (see [inference](/spec/generics/#inference)). A literal compared with `==`, `!=` or an ordering takes the other
operand's type as its expected type, so `xs == [1, 2]` compares a `List` with a `List` when `xs` is
one. So does a literal inside a value, on either side: with `held: Option[List[int]]`,
`held == Some([1, 2])` and `Some([1, 2]) == held` compare two `Option[List[int]]`s, and a number is
taken as the other side has it, `far == Some(5)` with `far: Option[long]`. That type is only suggested to it: where it is one no literal builds, such as a `Range`, the
literal is its default, so `(1..3) == [1, 2, 3]`
compares the range with a `Vector`, as any two sequences compare. Only a type demanded of the
literal, by a declaration, a parameter, a result or an ascription, is an error there:
`val r: Range = [1, 2]` is one.

Literals always build the library's types, even when a user type named `Vector` is in scope.

## Buffer

`Buffer[T]` is invariant, growable and mutable. `Buffer[int]()` is an empty buffer; `addOne(x)`,
`append(x)` or `b += x` appends in amortized constant time, `addAll(xs)`, `appendAll(xs)` or
`b ++= xs` appends each in turn, `prepend(x)` and `prependAll(xs)` put elements in front,
`insert(i, x)`, `insertAll(i, xs)` and `remove(i)` work at any index, `sizeHint(n)` makes room for
`n` elements at once, and `clear()` empties it. A buffer given itself to add or insert, `b ++= b`,
places the elements it held when the call began, once, and so does
[a view of it](#methods-every-iterable-has). `b(i)` and `b(i) = v` read and replace an element, and
an index outside `0..<length` traps at the caller's line. Its elements live in an array with spare capacity, which never holds a value
that is read before one is written, so a buffer needs no value to fill it with.

A buffer changes in place beyond adding and removing one element: `remove(i, n)` takes out `n`
elements from `i` on, `trimStart(n)` and `trimEnd(n)` the first or last `n`, `filterInPlace(p)` keeps
the elements that satisfy `p`, `mapInPlace(f)` replaces each with `f` of it (`f` returns the element
type), `patchInPlace(from, other, replaced)` replaces the `replaced` elements from `from` with those
of `other` (read before any change, so `b.patchInPlace(i, b, n)` is well defined), and
`reverseInPlace()` reverses. A buffer of `Eq` elements has `subtractOne(x)`, which takes out the first
element equal to `x` and answers whether there was one. A range or count outside the buffer traps at
the call (`n = 0` is always fine at `0..<length` and at `length`). A predicate or function given
to `filterInPlace` or `mapInPlace` must not change the buffer: the call traps once it returns to a
buffer whose length changed. Either may read it, and the function given to `mapInPlace` then finds
the elements before the one it was given already replaced.

## Vector

`Vector[+T]` is the default sequence: immutable, covariant and persistent. A changed vector shares
almost everything with the one it came from, so keeping both costs little, and either may be
changed again.

Its elements are in a tree of arrays of 32. The tree has a balanced middle and, at every level, a
prefix and a suffix beside it: the arrays at the two ends, which is where a vector grows. Reading
an element takes one array per level, and a vector of up to 2^31 elements has at most six. Adding
an element at either end makes a new array at that end of the bottom level, and only when that
array is full does the next level gain one; so `:+` and `+:` take amortized constant time.
`updated` copies the arrays on one path from the top of the tree to the element. Slicing cuts the
arrays at its two edges and shares the rest, so it takes time in the depth of the tree, not in the
length of the slice.

Every array in a vector's tree is exactly the size it holds and is never written once it is in the
tree. The library ends the filling of each with a release fence, before the array is stored in
another, and the vector's constructor ends with the fence [threads](/spec/threads/) describe, so a
vector made by one thread is whole to any other thread that reads it.

| Operation | Cost |
|---|---|
| `xs(i)`, `head`, `last` | O(log₃₂ n), at most six arrays |
| `xs :+ x`, `x +: xs` | amortized O(1) |
| `updated(i, x)` | O(log₃₂ n), one path copied |
| `slice`, `take`, `drop`, `takeRight`, `dropRight`, `splitAt`, `tail`, `init` | O(log₃₂ n) |
| `xs ++ ys` | O(min(length of xs, length of ys)) |
| `length`, `isEmpty` | O(1) |
| `iterator()`, `reverseIterator()`, `for`, `foldLeft`, `map`, `filter` | O(n), a leaf at a time |
| `Vector.newBuilder()`, `toVector` | O(n), each array made once |

A vector's iterators read one leaf after another, finding the next leaf only when one is used up.
A builder fills leaves of 32 as elements come and makes the tree above them once, at `result()`.

## ArraySeq

`ArraySeq[+T]` is the immutable sequence whose elements are in one array that nothing writes to
after it is made. There is no level between an index and its element, so `xs(i)` reads one array
however long the sequence is, but every operation that makes a changed sequence (`xs :+ x`,
`x +: xs`, `xs ++ ys`, `updated`) copies all of them: it is for elements built once and then read.
`slice` copies the elements it keeps. `ArraySeq.empty[T]()` and `ArraySeq.newBuilder[T]()` make one, as
does `toArraySeq` on any collection, or a literal whose expected type is an `ArraySeq`:

```avin
val xs: ArraySeq[int] = [1, 2, 3]
val ys = xs :+ 4 // [1, 2, 3, 4], a copy; xs is unchanged
val v = ys.toVector // a Vector of the same elements
```

| Operation | Cost |
|---|---|
| `xs(i)`, `length` | O(1) |
| `xs :+ x`, `x +: xs`, `updated(i, x)`, `slice` | O(n), a copy |
| `xs ++ ys` | O(length of xs + length of ys) |
| `map`, `filter`, `collect`, `flatMap`, iteration | O(n) |

Both `Vector` and `ArraySeq` compare and hash by their elements in order, and display as an array
does, `[1, 2, 3]`, where their elements display.

## Seq

`Seq[+T]` is what every indexed sequence shares, so a function over `Seq[T]` takes a list, a vector,
an `ArraySeq`, a range, an array, a buffer or a deque. A sequence supplies `length` and `apply(index)`, and has the rest
from them: `lift`, `isEmpty`, `nonEmpty`, `head` and `last` (trapping when empty) with `headOption` and
`lastOption`, read by index, `foldRight`, `indexWhere` (-1 when no element satisfies it), `toVector`,
an iterator, and `reverseIterator`, which walks
from the last element to the first. The [methods every Iterable has](#methods-every-iterable-has),
`foldLeft`, `exists`, `count` and the rest, it has as every collection does. A sequence that reaches
its elements another way overrides the ones that would be slow: a list walks from its front, so on a
list each of them takes time proportional to its length.

**Equality is written once on `Seq`**: two sequences with equal elements in the same order are equal
and hash alike, whichever kinds they are, so `[1, 2, 3] == List(1, 2, 3)` and `[1, 2, 3] == (1..3)`
are `true`, and a `Seq[int]` key finds an entry stored under a vector, a list or a range of the same
elements. The two sides need the same element type. A class of the program's own that implements
`Seq` is compared the same way unless it implements `Eq` itself. The same holds through `Any` and
trait-typed values: an `Any` holding a vector equals a list of the same elements, compared element
by element as `Any` values are, and the hashes agree, so a set or map keyed by `Any` finds a
sequence under any class of the same elements.

```avin
total(xs: Seq[int]) -> int = xs.foldLeft(0, (acc, x) -> acc + x)

total([1, 2, 3])                   // a Vector
total(Array.fill(4, 1))            // an Array
```

Impls add more to every sequence ([impl](/spec/declarations/#impl)), written once on `Seq` and
reached through generic code over `Seq[T]` as on each sequence type: `contains(element)` and
`indexOf(element)`, which compare with `equals` and are `exists` and `indexWhere`, so a list walks
itself once; where the elements are ordered, the sorts, `sorted`, `sortBy` and `sortWith`
([sorting](#sorting)); and the transformations and structural methods in
[methods every Seq has](#methods-every-seq-has).

```avin
present[T](xs: Seq[T], x: T) -> bool = xs.contains(x)

present([3, 1, 4], 4)              // true
Array.fill(2, "a").mkString("-")   // a-a
```

## Deque

`Deque[T]` is invariant, growable and mutable at both ends. `Deque[int]()` is an empty deque;
`prepend(x)` and `append(x)` (or `addOne(x)`) put an element at the front or the back in amortized
constant time, and `removeHead()` and `removeLast()` take one off and return it, trapping on an empty
deque. So a deque is a queue, `append` with `removeHead`, and a stack, `append` with `removeLast`.
`prependAll(xs)` and `appendAll(xs)` (or `addAll(xs)`) put several at an end in their order, and
`insert(i, x)` and `insertAll(i, xs)` at an index, moving the rest along. `d(i)` and `d(i) = v` read
and replace the element `i` places from the front, an index outside `0..<length` trapping, and
`clear()` empties it; a deque given itself to add places the elements it held when the call began,
once. Its elements live in an array as a ring that wraps
around from the array's end to its start, doubling as a buffer's does when full. A deque compares and
hashes by its elements in order, displays as `[1, 2, 3]`, has `mkString` where its elements display,
and is built by `Deque.newBuilder` and by a sequence literal where one is expected.

A deque has the same in-place operations as a buffer, with the same traps and the same meaning in
terms of the elements front first: `remove(i, n)`, `trimStart(n)`, `trimEnd(n)`, `filterInPlace(p)`,
`mapInPlace(f)`, `patchInPlace(from, other, replaced)`, `reverseInPlace()` and, for `Eq` elements,
`subtractOne(x)`. They work wherever the ring's elements wrap around the array's end.

```avin
val pending: Deque[string] = ["build", "test"]
pending.prepend("fetch")
while pending.nonEmpty do run(pending.removeHead())
```

## Priority queues

`avin.collections.mutable.PriorityQueue[T]` is a mutable binary heap: elements go in in any order
and `dequeue` takes out the greatest. `PriorityQueue[int]()` orders by the element type's `Ord`;
`PriorityQueue.withOrdering(compare)` takes a comparison, positive where its first argument is to
come out before its second. A queue giving the least first is made with `Reverse` elements or with
`reverseOrder`, and `compareBy` and `thenBy` build the comparison from keys.

```avin
val q = PriorityQueue[int]()
q.enqueue(3, 9, 1)
q += 5
q.head           // 9, left in the queue
q.dequeue()      // 9
q.dequeueAll()     // [5, 3, 1], and q is empty

val soonest = PriorityQueue.withOrdering(reverseOrder(compareBy((t: Task) -> t.due)))
```

`enqueue(xs*)`, `addOne(x)`, `addAll(xs)`, `+=` and `++=` add, each in O(log n) per element;
`dequeue` and `head` trap on an empty queue, `dequeueOption` and `headOption` answer `None`;
`size`, `isEmpty` and `nonEmpty` take constant time, and `clear()` empties the queue.
`copy()` makes an independent queue with the same comparison, and `PriorityQueue.newBuilder` a
builder. A queue is `Iterable`: `iterator()` and `toVector` give the elements in heap order, the
greatest first and the rest in no promised order, and a queue may be
[changed while a loop reads it](#changing-a-collection-while-a-loop-reads-it): the loop goes over the
elements the queue had when it began, without those taken out since. `toSortedVector()` gives the elements in the order `dequeue` would,
leaving the queue as it is, and a queue displays its elements in that order: `PriorityQueue(3, 9, 1)`
shows as `[9, 3, 1]`. Elements the comparison finds equal come out in no promised order; the
queue is not stable.

## Queue

`Queue[+T]` is an immutable first-in, first-out sequence. `Queue(1, 2, 3)` has 1 at its front and
`Queue.empty[int]()` is empty. `q.enqueue(x)` makes a queue with `x` after the others and
`q.enqueueAll(xs)` one with every element of `xs`; `q.dequeue` answers the front element and the
queue of the rest as a pair, trapping on an empty queue, `q.dequeueOption` answers `None` instead,
and `q.front` and `q.frontOption` read the front. Each leaves `q` as it was, so any earlier
version stays usable. The elements are held in two lists, the front in order and the back reversed;
when the front runs out the back is turned around into it. `enqueue`, `dequeue`, `front` and `isEmpty`
take amortized constant time. `q(i)` steps through the front to its element, and for one in the back
through the whole front and then the back from the queue's last element: never more steps than the
queue has elements, and no list is made.

A queue is a `Seq`, front first, so it has every sequence method, compares and hashes as any sequence
does (equal to a `Vector` or `List` of the same elements, however its two lists are split),
displays as `[1, 2, 3]` and is built by `Queue.newBuilder`. It is covariant: `enqueue` and
`enqueueAll` take `W >: T`, so enqueueing a `Cat` to a `Queue[Dog]` makes a `Queue[Animal]`. `map`,
`filter`, `filterNot` and `flatMap` answer queues.

```avin
val jobs = Queue("build", "test")
val (next, rest) = jobs.enqueue("deploy").dequeue
```

## Sorting

Every sequence sorts into a new one, and the mutable sequences also sort in place. A comparison is
what `Ord.compare` answers: negative, zero or positive as its first argument orders before, with or
after its second.

- On every `Seq`: `sorted` where the elements are `Ord`, ascending, and `sortedDescending`,
  descending; `sortBy(key)`, ascending by
  a key that is `Ord`; and `sortWith(compare)`, by any comparison. They answer a `Vector` and leave
  the sequence as it was. A `List` has its own four, which answer a `List`, as its `map` and
  `filter` do: a list sorted is usually used as a list, walked from its front or matched with `::`,
  and the conversion would otherwise be the caller's every time. A vector needs no sorts of its own,
  since `Seq`'s already answer a vector.
- On `Array`, `Buffer` and `Deque`: `sortInPlace()`, `sortInPlaceBy(key)` and
  `sortInPlaceWith(compare)` reorder the elements in place and answer unit, and where the elements
  are `Ord`, `sortInPlaceDescending()` as well. A deque sorts front
  first, wherever its ring starts. Being sequences, they also have `sorted`, `sortBy` and
  `sortWith`, answering a sorted `Vector` and leaving the collection as it was.

**Every sort is stable**: elements that compare equal keep the order they had, so sorting by one
field and then by another orders by the second with the first breaking ties. **Every sort takes
time proportional to n log n comparisons in the worst case** and memory for one copy of the
elements: it is a merge sort, which sorts runs of 16 elements by insertion and then merges them
pairwise between the elements and one scratch array, the runs doubling each pass.

**`sortBy` and `sortInPlaceBy` compute `key` once for each element**, before any comparison, and
sort the elements as their keys sort; so a key that is costly to compute, such as a string built from
the element, costs n computations rather than one per comparison, at the price of an array of the
keys. `sortWith` calls `compare` as the sort needs it, and `sorted` is `sortWith` by `compare`.

```avin
data Entry(rank: int, name: string)

val entries = [Entry(2, "b"), Entry(1, "a"), Entry(2, "c")]
entries.sortBy(e -> e.rank)                         // a, b, c: b still before c
entries.sortWith((x, y) -> y.rank.compare(x.rank))   // b, c, a
val scores: Array[int] = [3, 1, 2]
scores.sortInPlace()                                 // [1, 2, 3]
```

**Ordering toolkit.** A `Vector` and an `ArraySeq` are `Ord` where their elements are, as a `List` is: element by
element, the first pair that differs deciding, and a sequence ordering before every longer one it
begins. **Descending order by a key is `Reverse`**; `sortedDescending` is only the whole elements'
order turned round, and being stable it keeps equal elements in their order, which `sorted.reverse`
would turn round with the rest. `data Reverse[T: Ord](value: T)` orders the opposite way to `value`, and as a sort key, alone or one
part of a tuple, it sorts descending: `people.sortBy(p -> (Reverse(p.age), p.name))` is oldest first,
ties by name. `Reverse(Reverse(x))` orders as `x`. `clamp(x, lo, hi)` is `x` limited to `lo ..= hi`
and traps where `hi < lo`. For `sortWith`, `compareBy(key)` is the comparison of two values by their
keys, `reverseOrder(cmp)` the same comparison the other way round, and `thenBy(first, second)` the
first, with the second deciding where the first finds two values equal:
`people.sortWith(thenBy(reverseOrder(compareBy(p -> p.age)), compareBy(p -> p.name)))`.

**A sequence in ascending order is searched by halving.** On a `Seq[T]` with `T: Ord`,
`search(x)` answers a `SearchResult`: `Found(i)` where `i` is the index of the **first** element equal
to `x`, or `InsertionPoint(i)` where `i` is the index `x` would have if put in, that of the first
element ordering after it, or the length. It takes O(log n) comparisons, and an index read by
position is O(log n) on a vector, an array or a range; a list or a queue is copied once, in O(n),
rather than walked to each element looked at. `search(x, from, until)` looks only at that
window, the two held to the sequence as a count is, and answers indices of the whole sequence.
`searchBy(key, wanted)` is the same for a sequence in ascending order of `key`, comparing `key` of
an element with `wanted` (a `K: Ord`). A sequence that is not in order gives some answer but not a
meaningful one. `SearchResult` is a data type, so `==` and `match` work on it.

```avin
val xs = [1, 3, 3, 5]
xs.search(3)      // Found(1)
xs.search(4)      // InsertionPoint(3)
xs.search(9)      // InsertionPoint(4)
xs.search(3, 2, 4) // Found(2)
```

Strings order by code point (their bytes, which in UTF-8 order the same), so every capital comes
before every small letter. Reals order by value, the infinities at the ends and
[NaN after them all](/spec/equality-and-memory/#equality), so `[2.0, real.NaN, 1.0].sorted` is
`[1, 2, NaN]`; `-0.0` and `0.0` are equal and keep their order. Sorting elements without `Ord` by
`sorted` or `sortInPlace()` is a compile-time error naming the bound, and `sortWith` is the way to sort
them.

## Ranges

`a..b` (inclusive) and `a..<b` (exclusive) are expressions that construct an immutable
`Range[T]`, which is a `Seq`. Each endpoint is evaluated once, left to right. The default step is
+1, so a descending range is empty; `by` sets another step. Iteration stops without stepping past the
type's maximum. Range **patterns** in `match` arms are a separate feature: a test, not a value.

Spaces around `..` and `..<` are allowed and change nothing: `1 .. 10` is the same range as `1..10`,
in an expression, a `for` and a pattern alike. `avin fmt` always writes ranges unspaced; spaces are allowed and mean the
same. The operands may be any expression (`0..<n`, `-1..1`, `f(x)..xs.length`, `(a + 1)..b`,
`0..<n - 1`, `i + 1..<n`): the range binds tighter than `by`, a comparison and an alternative's `|`
(`0..n by 2`, `'a'..'z' | 'A'..'Z'`) and looser than arithmetic. A sign written after `..<` would
run into it as one operator, so `fmt` keeps that one spaced (`0 ..< -1`); after `..` it is not
(`0..-1`).

`a..b by s` is the infix call `(a..b).by(s)`: a negative step counts down, so `10..0 by -2` is 10, 8,
…, 0, and a step of zero traps. A range is empty when its start already lies past its limit in the
step's direction, and `r.isEmpty` says so. Iteration never steps past the largest or smallest
value of the type: `for i in 2147483640..2147483647 by 5` yields 2147483640 and 2147483645 and stops.

A `Range` of `int`s is a `Seq[int]`, and answers its own sequence questions from its bounds in
constant time: `length` (trapping for a range of more values than the largest `int`, such as
`int.MinValue..int.MaxValue`), `r(i)`, which is `start + i * step` and traps outside `0..<length`, and
`contains(x)`, which is whether `x` lies between the first and last values a whole number of steps
from the first, so `(1..<10 by 3).contains(7)` is true and `.contains(8)` false. `lift(i)`, `head`,
`last` and their `Option` forms are answered from the bounds too, so they work on a range too long
for `length`. Everything else
it has as [every sequence](#methods-every-seq-has) does, and what those make of it, `map` and
`filter` as much as `take` and `reverse`, is a `Vector`: `(1..5).map(x -> x * x)` is
`[1, 4, 9, 16, 25]`. Two answer otherwise, `takeWhile` and `dropWhile`.

**`takeWhile(p)` of a range is lazy.** It answers a `RangePrefix`, the sequence of the values before
the first that fails `p`. It calls `p` on a value only when that value, or a later one, is first
asked about, in order and once at most for each, so a traversal that stops early stops the calls of
`p` too. This tests only divisors up to the first that divides `n`, and makes no collection:

```avin
isPrime(n: int) -> bool = n >= 2 and (2..n).takeWhile(d -> d * d <= n).forall(d -> n rem d != 0)
```

`length`, `last`, `==` with an equal sequence and displaying it read the whole prefix. It displays as
the vector of its values, `[2, 3, 4]`. Since `p` is called when the prefix is read, a variable that
`p` reads is read then; `toVector` settles the values at once.

**`dropWhile(p)` of a range is a range**, from the first value that fails `p` on:
`(1..10 by 3).dropWhile(x -> x < 5)` is `7..10 by 3`. It calls `p` at once, on the values up to that
one, and goes through none after it.

A range displays as it is written, its bounds as given and `by` and the step where the step is not
1: `1..5`, `0..<10`, `0..<10 by 2`, `10..1 by -3`. Its `Debug` form is the same, so `println(r)`,
`s"$r"`, `f"${r}%8s"` and `debug(r)` all show that text, and a range inside a collection, an option or
a tuple shows it there. A `NumericRange` displays the same way.

### Ranges of other integer types

Where the endpoints are integers of a type other than `int`, `a..b` and `a..<b` make a
`NumericRange[T]` of that type, a `Seq[T]` that behaves as `Range` does: an integer literal endpoint
takes its type from the other, `by` takes a step of type `T`, a zero step traps, and iteration never
passes the largest or smallest value of `T`. `lift`, `r(i)`, `head`, `contains(x)` and `isEmpty`
are answered from the bounds without wrapping, so a range from the smallest `long` to the largest contains 0, and an
`i8` range from 100 to 127 by 20 has the values 100 and 120. `length` traps for more values than an `int`
holds, as it does for `Range`; a range of `long`s past that still answers `head`, `last` and
`lift(i)`. A range whose ends lie more than the largest `long` apart cannot be counted, so
`last` and `length` on it trap, while iterating it, `lift` and `contains` work.

```avin
val big: long = 5000000000
val r = 0..big by 1000000000
r.length      // 6
r.last        // 5000000000
r.contains(3000000000)   // true
```

## for comprehensions

A `for` with `yield` is sugar over collection methods: generators become `flatMap`/`map` and guards
become lazy filters. A source is admitted by what it is, nominally: an `Iterable`, or a type
implementing the [standard constructor traits](/spec/generics/#functor-applicative-monad-traverse)
(below). Scope and the order of evaluation follow the source. A `for` without `yield` is a loop over the source's `iterator()`, described next.

`for pattern in xs` followed by an indented body, or `for pattern in xs do body` on one line, runs the
body once per element, binding each by the pattern: a name, `_`, a tuple or a variant pattern that
every element matches. Each element is a new binding, so a closure made in the body keeps the
element it saw. `break` and `continue` work as in `while`, and so does an `else` after the body: it
runs when the source is used up without a `break`, every `break` value and the `else` must agree in
type, and the loop is then an expression of that type. An `else` on a loop that no `break` leaves
[is warned of](/spec/operators-and-control-flow/#an-else-that-always-runs-is-warned-of). Without an
`else`, a `break` may carry no value. A range written in place (`0..<n`, of any
integer type) is counted without making a `Range`, and an array is indexed; anything else must
conform to `Iterable` and is traversed through its `iterator()`, which is what `foreach` does for
the library's collections, and lets `break`, `continue` and `return` leave the body directly.
Conformance is by name, as everywhere: a class or data type declaring `Iterable[A]` among its
parents or given it by an impl, an `Iterator`, a type parameter bounded by `Iterable` or by a trait
requiring it, or a union whose every member is one. A type that merely has an `iterator()` method is
not a source until it conforms, and neither is an `Option` or an `Either`, which have `iterator()`
but are not `Iterable`s (`toList` makes one of an option's value). Any other source, such as an
`int`, is an error that names its type.

```avin
for i in 0..<n do total += i
for (name, age) in people
  if age < 18 then continue
  println(name)

val firstAdult = for (name, age) in people
  if age >= 18 then break name
else "nobody"
```

A loop takes the clauses a comprehension does (below): several generators separated by commas,
`if` guards after each, and value definitions `pattern = value` between them. It runs as the loops
they would be written as one inside another: each generator a `for` over its source inside the one
before it, each guard an `if` around the rest, each definition a `val` before the rest. So a later
source is evaluated anew for each element of the earlier generators, a guard is tested once for each
element that reaches it, and `break` and `continue` act on the innermost generator's loop, as in the
nested form; `return` leaves the function from any depth. Since no one loop owns its `break`s, a
loop with several generators takes no `else`; one generator with guards and value definitions does.
Each generator is counted, indexed or
iterated as a loop of its own is, so a loop over ranges and arrays allocates nothing.

```avin
for i in 0..<n, j in i + 1..<n if a(i) > a(j) do swaps += 1
// runs as
for i in 0..<n
  for j in i + 1..<n
    if a(i) > a(j) then swaps += 1

for x in xs if x > 0, y = f(x), z in g(y)
  println(z)
```

The one-to-a-line block form after `for` is a comprehension's alone: a loop's clauses go on the
`for` line, and an indented line after them is its body.

### Generators, guards and `yield`

A comprehension is `for`, one or more generators separated by commas, and `yield` with the value
to collect, on the rest of the line or in an indented block. A generator is `pattern in source`,
and any number of guards, `if condition`, may follow it. Between the generators, and after the last,
come value definitions, `pattern = value`, each with guards of its own. When the generators do not
fit on one line they go one to a line in an indented block after `for`, a line starting with `if`
adding a guard to the generator or definition above it, and `yield` starts the line after the block.
Generators on the `for` line may also be followed by `yield` on the next line, indented under it, with
its value on the rest of that line or in a block indented under `yield`; nothing else follows the
`yield` line inside that indentation. `yield` is a keyword.

```avin
others(c: int) -> Vector[int] =
  for d in 0..<3 if d != c
    yield d
```

```avin
val pairs = for x in xs, y in ys if x < y yield (x, y)

val grid = for
  row in 0..<height
  if row rem 2 == 0
  col in 0..<width
  cell = row * width + col
yield cell * cell

val priced = for item in order, (name, cost) = lookup(item) if cost > 0 yield s"$name: $cost"
```

The last generator's source is called with `map` and the yielded value, every earlier one with
`flatMap` and the rest of the comprehension, and each guard becomes `withFilter` on the source it
follows:

```avin
for x in xs if p(x), y in ys yield f(x, y)
xs.withFilter(x -> p(x)).flatMap(x -> ys.map(y -> f(x, y)))
```

A value definition is evaluated once for each element that reaches it and binds by its pattern,
which matches every value as a `val`'s does, in its guards, the later generators and definitions,
and the yielded value. Definitions that no guard follows are bound beside the element in the
function passed to its generator's source, as `val`s are in a block:

```avin
for x in xs, y = f(x), z in g(y) yield h(z)
xs.flatMap(x ->
  val y = f(x)
  g(y).map(z -> h(z)))
```

A guard after a definition has to see its value before the element goes on, so the definition, and
every one before it after the same generator, pairs each element with its value through `map`, and
the guard and everything after it take the pair apart. On a collection `map` makes a collection, so
such a definition is evaluated for every element before its guard tests any:

```avin
for x in xs, y = f(x) if p(y) yield h(y)
xs.map(x -> (x, f(x))).withFilter(pair -> p(pair.1)).map(pair -> h(pair.1))
```

A guard may bind names with [`is`](/spec/operators-and-control-flow/#is), and everything after it sees
them: the later guards, definitions and generators, and the yielded value. The answer of a filter's
function is only a `bool`, so from the first such guard on, the rest of the generator's clauses are
one function of the element, nested as a loop's are, and the source's `flatMap` keeps what that
function makes. The guard is tested once for each element, the kind of the result is the one the
comprehension has without it, and what follows it runs for one element before the next is tested:

```avin
for w in words if table.get(w) is Some(n), k = n + 1 if k > 3 yield w * k
words.flatMap(w ->
  if table.get(w) is Some(n)
    val k = n + 1
    if k > 3 then Some(w * k) else None
  else None)
```

Where another generator follows, the function gives its elements, or none where a guard failed. A
source that is neither an `Iterable` nor an `Option` has no empty value to answer with, so three
calls take the place of `flatMap`: `map` tests the guards and holds what is left to do in an option,
`filter` keeps the elements whose guards held, and `map`, or `flatMap` where a generator follows,
does the rest.

A definition binds in its generator's scope, as a `val` does in a block: it may not bind a name the
generator or an earlier definition after it binds, though a later generator may bind any name again.
A comprehension starts with a generator.

The calls are checked as if written out, so the first source decides the result's type: `map` and
`flatMap` on a `List` give a `List`, on a `Vector`, an `Array`, a `Buffer` or a `Deque` that collection, on a
`Set` a `Set`, on an `Option` an `Option`, and on a `Range`, which holds only a progression, or any
other `Seq`, a sequence of the program's own among them, a `Vector`, through the
[methods every Seq has](#methods-every-seq-has). A `Map`'s elements are its entries as `(key, value)` pairs, and a comprehension over one
yields pairs and makes a `Map`. Over a mutable `Set` or `Map` the result is a new mutable set or map,
as over an `Array`, a `Buffer` or a `Deque` it is a new one of those, and the source is unchanged. `flatMap` on the library's collections takes any `Iterable` from its
function, so a later generator may draw from another kind of collection than the first; an
`Option`'s `flatMap` takes an `Option`.

**Which sources a comprehension takes is decided by conformance, never by the methods a type
happens to have.** Each source is checked for the role the desugaring gives it, then its calls are
checked as written out:

- **The last generator's source** is an `Iterable`, or its type's constructor implements `Functor`
  or `SendableFunctor`.
- **A generator followed by another**, or by a definition a guard follows, is an `Iterable`, a
  `Monad` or a `SendableMonad`, so a comprehension over futures is a future, as before.
- **A guard** filters an `Iterable` through `withFilter`, lazily as below, and any other source
  through `Filter`'s `filter`. The views `withFilter` makes are `Iterable`s themselves, so the calls
  after a guard are on an `Iterable` too.
- **In generic code** the bounds decide: `fa: F[A]` with `F[_]: Monad & Filter` takes every role,
  and with `F[_]: Functor` alone only the last generator's.

So `Option`, `Result[_, E]` and `Either[L, _]` draw in a comprehension as the collections do, and so
does a type of the program's own that implements `Monad` (and `Filter`, for guards). A type with a
`map` and a `flatMap` and no such impl is no source:

```avin
for x in box, y in other yield x + y
// error: `box` is a `Box[int]`, which is neither an `Iterable` nor a `Monad`, and a generator
// followed by another draws only from those: declare `impl Monad for Box`
```

A source admitted for its role whose call still fails is reported at the generator that caused it:
in `for p in parser, n in maybeInt yield …` where `parser` is a `Parser[int]`, the error names the
second generator, an `Option[int]` where `Parser`'s `flatMap` takes a function yielding a `Parser`.
A guard on a source that is neither an `Iterable` nor a `Filter` names the guard and the bound it
needs. A refused source is told what to declare where the module can declare it: the impl, for a
type of its own, or the bound, for a constructor parameter (add `Monad` to the bounds of `F`);
another module's type, such as `Result`, which is no `Filter`, is only refused.

`withFilter` is lazy. It returns a view of the collection that tests each element just before
`map`, `flatMap` or `foreach` uses it, and another `withFilter` on the view combines the tests. So
the order of evaluation follows the source element by element: the first source is evaluated once,
then for each of its elements its guards run and, for an element that passes them, the next
generator's source is evaluated anew and its elements taken in turn, down to the yielded value. A
guard that prints shows its output interleaved with the yielded values', not all before them.
`Option`'s `withFilter` is its `filter`, since with one value at most the two are the same.

Each generator binds by its pattern, as a `for` loop does: a name, `_`, a tuple or a variant pattern
that every element matches; a pattern some elements would not match is an error, not a filter. The
bindings are visible to the generator's guards and to everything after it, and each element is a
new binding. A guard is a `bool`. The guards, the value definitions and the yielded value are
functions passed to the sources' methods, so `return`, `break`, `continue` and `?` cannot leave
them, though a loop inside the yielded block may be left as usual. A `for` without `yield` is not
built of these calls but of nested loops, which `break`, `continue` and `return` leave as usual.
