---
title: User interfaces
summary: "User interfaces are the package dev.avinlang.ui, not a module of the standard library: depending on it, and the language rules a window's program meets."
weight: 28
---

A program with a window reaches it through **the package `dev.avinlang.ui`**, written in Avin in its
own repository, `github.com/avin-lang/ui`, and not a module of the standard library. It binds two
Sysl packages, **syslui**, which lays a tree of views out, paints it, measures its text and routes
its events, and **syslui-sdl**, which opens the window and runs the frame loop, and on them stands a
layer written in Avin: components and the state they keep. A program adds it to its dependencies,
and its module's import binds `ui`:

```text
dependencies {
  ui { git = "github.com/avin-lang/ui", version = "0.0.1" }
}
```

```text
import dev.avinlang.ui.{View, app, button, column, invalidate, run, text}
```

The package's README is its reference: views and their modifiers, colours, controls, signals, the
application and its frame loop, drawing and tapping a tree with no window, components and state,
and work handed to the main thread. Its examples, a counter, a ticker driven by another thread and
a list of things to do, are in its `examples` directory. The compiler knows nothing of user
interfaces: what follows is what the package does with the language's own rules, which this
specification states where they belong.

## Views

Every view, control and signal is syslui's own, reached through
[handles](/spec/sysl-bindings/#handles), and a view's children cross into syslui as [a collection of
handles](/spec/sysl-bindings/#collections-of-handles): a view closed with `close()` and then given to
a container stops the program at the call, naming its class.

### Colours

A colour is an `int` holding `0xRRGGBB`. syslui takes it as a `u32`, which an Avin `int` reaches as
any [integer parameter](/spec/sysl-bindings/#integer-parameters) does, converted with a check: a
negative colour stops the program where the modifier was called.

## Components and state

A component's state lives in Avin objects, `State[T]`, `Derived[T]` and the `Scope` a component asks
for what it keeps across builds. Each is mutable, so none is
[sendable](/spec/threads/#what-is-shared), and a closure for another thread cannot capture one:

```text
error: what is passed for `body` of `spawn` may use only sendable values from around it, but it uses `count`, a `State[int]`, whose field `held` is a `var`; make it a `val`
```

## Threads

The window runs on the [main thread](/spec/threads/#lightweight-threads), and its frame loop runs
the threads [pinned to it](/spec/threads/#pinned-to-the-main-thread). Another thread changes the
interface by handing the main thread something to do: a message for an `Inbox[T, R]`, whose `T` and
`R` are bounded by `Sendable`, or a `@sendable` piece of work posted. Making an inbox, handling the
work waiting and running a window reach the main thread's own state, a module-level `var` and a
mutable map among it, so a thread's body or a future's body that does any of them does not compile:

```text
error: what is passed for `body` of `spawn` may run on another thread, which shares the program's module-level state, but through `inbox` it reaches `inboxes`, a module-level `var`, which every thread would share; share it through an `Atomic` or a `Mutex` held in a `val`
```

What the type rules cannot see stops the program: an inbox asked from the main thread's own code,
which would wait for itself, and `run` called on a pinned thread, whose frames the main thread's
code runs.

The execution corpus checks these rules against a small binding of the same shape kept in the
avin repository, `tests/packages/ui_fixture`, over the Sysl test package `tests/sysl/views`, so
the language is tested without the package and the package is tested in its own repository.
