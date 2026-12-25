---
title: Profiling
summary: "`avin run --profile`: how often each function is called, and where a program's time and memory go."
weight: 25
---

`avin run --profile` runs a program and then says, on standard error, how many times each of its
functions was called, how long they took and how much memory they allocated. It is the first thing to
reach for when a program is slower than it should be.

## Finding a slow function

This program counts the different words among twenty thousand:

```avin
word(i: int) -> string = s"w${i * 31 rem 4000}"

seen(words: Vector[string], word: string) -> bool =
  words.exists(w -> w == word)

distinct(count: int) -> int
  var words: Vector[string] = []
  for i in 0..<count
    val next = word(i)
    if not seen(words, next) then words = words :+ next
  words.length

main() = println(distinct(20000))
```

```sh
avin run words.avin --profile
```

```text
4000
avin: profile: 5 functions called, 613ms
     calls    self   total  memory  function
    20,000   337ms   608ms   960kB  seen words.avin:3
40,006,000   270ms   270ms       0  lambda in seen words.avin:4
    20,000  3.68ms  3.68ms  1.61MB  word words.avin:1
         1  1.11ms   613ms   839kB  distinct words.avin:6
         1  42.8us   613ms    233B  main words.avin:13
```

- **calls** is how many times the function was called.
- **self** is the time spent in the function itself, without the functions of the program it calls.
  The rows are in this order, so the function to look at is at the top.
- **total** is the time from the function's call to its return, the functions it calls included. A
  recursive function's total counts its outermost calls only.
- **memory** is what the function itself allocated, in bytes, collected since or not.

Nearly all of the time is in `seen`, and the count beside its lambda says why: forty million
comparisons to look at twenty thousand words, since each word is compared with every word found so
far. A set finds a word without looking at the others:

```avin
word(i: int) -> string = s"w${i * 31 rem 4000}"

distinct(count: int) -> int = (0..<count).map(word).toSet.size

main() = println(distinct(20000))
```

```text
4000
avin: profile: 3 functions called, 8.58ms
 calls    self   total  memory  function
     1  6.43ms  8.40ms  13.5MB  distinct words.avin:3
20,000  1.97ms  1.97ms  1.61MB  word words.avin:1
     1  78.5us  8.48ms    233B  main words.avin:5
```

The same answer comes seventy times sooner, for more memory.

## What a row is

A row is a function the program or one of its packages declares, with the file and line of its name.
A generic function has one row for all the types it is used at, and each overload has its own. A
function declared inside another is `outer.inner`, a lambda is `lambda in outer`, and what an actor
does with a message is `Actor.receive`. Two lambdas of one function on one line are told apart by
the column each begins at: `lambda in main words.avin:9:12` and `lambda in main words.avin:9:38`.

The standard library's functions have no row: what `sorted` costs is part of the function that called
it. So is the code of an argument passed by name and of a parameter's default.

The report shows the 20 functions at the top and says how many more there are; `--profile=all` shows
every one that was called.

## The same report every time

The counts are exact, and the same at `-O0` and `-O2`; only the times change from run to run.
`--no-times` leaves them out and sorts by calls, so that two reports can be compared:

```sh
avin run words.avin --profile --no-times
```

```text
avin: profile: 5 functions called
     calls  memory  function
40,006,000       0  lambda in seen words.avin:4
    20,000  1.61MB  word words.avin:1
    20,000   960kB  seen words.avin:3
         1   839kB  distinct words.avin:6
         1    233B  main words.avin:13
```

In a program with several threads, the memory can differ too, by what a thread allocates when it has
to wait.

## Waiting and threads

Time spent waiting is not counted: asleep, for a lock, a channel, a socket, another thread or a line
of input. Each function's time is added up over every thread that ran it, so in a program that keeps
several processors busy it can be more than the time in the report's first line, which is the time
that passed.

## When the program does not reach its end

The report is written however the program ends: when `main` returns, at `exit` and at a trap, after the
trap's message. A program that never ends is stopped with Ctrl-C, which writes the report first. A
stack overflow is the exception, and writes none.

## What it costs

A program run without `--profile` has none of this in it. With it, each call of one of the program's
functions takes about ten nanoseconds more, which nobody notices in a function that does some work.
A tiny one called tens of millions of times looks slower than it is, as the lambda above does: without
the profile the whole program takes 0.2 seconds, not 0.6. The counts are right either way.

A profiled program also needs more stack where a function's last act is to call a function value or
the library, since the caller then stays on the stack until that call returns. A program that makes such
calls without end can overflow the stack when profiled; a function that ends by calling itself or
another function of the program is not affected.

`avin build --profile` builds an executable that reports in the same way each time it is run.
