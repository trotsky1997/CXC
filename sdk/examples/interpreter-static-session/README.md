# Function-local static session

The normal workspace application owns a memory stream in a function-local
static C++ object:

```text
cx run -p cxc-interpreter-static-session --json
cxc --interpret --json -I sdk/runtime/include sdk/examples/interpreter-static-session/main.cpp
```

Native lowering emits the actual local-static guard, constructor call and exit
registration. Two calls borrow the same constructed session. Its stream stays
open through main and closes through the registered destructor after main
returns. JSON therefore captures the initialized/main/closed output in that
order while retaining the main result 42.

The interpreter's single executor consumes the target ABI's guard width. Failed
C++ initialization aborts the guard so a later call can retry; recursive entry
reports a structured termination error. Exit handlers use actual typed local
function identities and execute in reverse registration order, before older
native fini-array hooks. A handler can register a new handler. Guards, callbacks,
globals and stream handles belong to one execution and are reset for another.

Thread synchronization, TLS destructor lists, dynamic loader/DSO finalization
and a complete host C++ ABI are outside this initial path. Named modules and
`import std` are still subject to the documented native module boundary. The
separate scalar REPL does not acquire full translation-unit semantics from this
example. Only implementation and source tests were written; no run was made.
