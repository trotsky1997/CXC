# Callback applications with the native interpreter

From the CXC workspace, the two ordinary C sources use a stored function table
and a borrowed context object:

```text
cx run -p cxc-interpreter-callbacks --json
cxc --interpret --json sdk/examples/interpreter-callbacks/main.c sdk/examples/interpreter-callbacks/callback.c
```

The stored handler adds the supplied context value to 40 and returns 42. Both
translation units are lowered by the native C frontend and consumed by the
existing merged LowIR reader. The pointer is an interpreter function identity,
and the context remains an owned local object throughout the callback.

The C++ application uses the installed self runtime's actual owning callback:

```text
cx run -p cxc-interpreter-function --json
cxc --interpret --json --runtime=freestanding -fno-exceptions -fno-rtti sdk/examples/interpreter-callbacks/functional.cpp
```

`functional.cpp` creates and copies a stateful callable, moves a function owner,
invokes both remaining functions, resets one, and releases the other at scope
exit. The callable's live-object count returns to zero. Repetition under a
finite object budget exercises the real release path. The package selects
`--runtime=freestanding` so this source consumes the SDK's own `std::function`
implementation, not a hosted library substitute. It requires a CXC prefix with
the corresponding source SDK headers installed.

The interpreter resolves the owner's invoke/clone/destroy function pointers
using their explicit native ABI signatures and executes those local bodies.
Basic new/delete use its owned heap; exceeding that heap's limits reports a
structured execution error. Aligned/nothrow imports, `new_handler`, a complete
foreign C++ runtime and arbitrary native callbacks are outside this initial
subset. Module/import interpretation is not implied by header consumption.

Source and CLI fixtures are supplied without a build or run in this delivery.
