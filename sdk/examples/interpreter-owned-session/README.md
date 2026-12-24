# Owned session interpretation

The normal CX project entry consumes two actual C++ translation units and the
SDK's explicit interpreter stream API:

```text
cx run -p cxc-interpreter-owned-session --json
```

`PendingSession` owns a `cx::interpret::memory_stream` member. Its constructor
throws after that member has completed construction. The frontend emits member
cleanup; the interpreter runs it and closes the real memory-stream handle. The
complete `PendingSession` destructor must not run. The example repeats this
under an explicit stream/object budget rather than replacing runtime calls with
a second mock implementation.

The other source path moves a stream, reads its owned byte copy, and throws a
`SessionFailure`. `SessionError` is its second, non-virtual base. Its catch
reference therefore requires an actual RTTI-derived adjustment. Rethrowing
preserves the complete exception and an outer derived reference sees both base
subobjects. The application returns 42 and writes `owned session = 42` through
the existing bounded output import.

The CXC source entry is the same normal lowering and execution path:

```text
cxc --interpret --json -I sdk/runtime/include -I sdk/examples/interpreter-owned-session sdk/examples/interpreter-owned-session/main.cpp sdk/examples/interpreter-owned-session/session.cpp
```

The Cpp2 member uses CX's existing cppfront translation and Strict precondition,
then the native C++ frontend and interpreter. Its one translation unit includes
the explicit Cpp1 interoperability implementation before the Cpp2 `main`:

```text
cx run -p cxc-interpreter-owned-session-cpp2 --json
```

This is Cpp2 consumption through the existing translator. CXC does not become a
Cpp2 parser, and the example does not claim named-module or `import std`
semantics. The existing `cxc-interpreter-packet` member provides the ordinary C
counterpart using the same owning byte-stream service.

`<cx/interpreter_stream.hpp>` is an opt-in installed SDK header. Its owner is
move-only and supports borrowed handle observation, explicit release, read,
write, seek, tell and idempotent close. The imports belong to the interpreter;
they are not native FILE or OS-handle functions. Invalid closed-handle use and
resource exhaustion report the execution component's structured errors. The
separate scalar REPL retains its documented bounded language subset.

This change supplies implementation, projects and unit/CLI source fixtures.
No compiler, interpreter or test was run for this delivery.
