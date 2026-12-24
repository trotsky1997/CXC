# Native local-static lifetime in the interpreter

The actual native lowering already emits `__cxa_guard_acquire`, release, abort,
and C `atexit` registration for ordinary function-local static C++ objects.
The interpreter now consumes that path rather than reporting an unavailable
external call. It uses the target model's four/eight-byte guard width and the
frontend's real guard allocation. Completion writes the initialized first byte;
a failed constructor's existing exception cleanup aborts acquisition, allowing
the next declaration entry to retry. Recursive acquisition is an explicit
termination error rather than an unbounded spin.

The runtime has one executor thread. This implementation supplies that
single-executor guard semantics, not host thread synchronization. Thread-local
exit lists, `__cxa_atexit`/DSO unloading and a general threaded C++ ABI remain
outside this subset.

`atexit` accepts an actual interpreted fixed `void()` function identity. The
registered list is owned by one `Engine::run`, bounded by its object budget,
and returns nonzero if registration capacity is exhausted. Normal completion
consumes callbacks in reverse registration order. A callback is removed before
it executes, so registration from a callback executes the new handler next and
never repeats an old handler. Native fini-array hooks enter this ordering as
the oldest actions, preserving their existing reverse-priority execution.
Callbacks retain the normal instruction, cancellation, call and output limits.
An escaping C++ exception terminates the interpreted exit sequence with its
real source diagnostic.

Main's scalar result is retained while callbacks run, and their output is part
of the ordinary captured stdout. Globals, owned heap, explicit stream handles
and argv remain alive during these callbacks. An execution error abandons the
exit sequence and releases interpreter resources; it does not simulate a
successful language exit or call arbitrary host teardown hooks. Another run
constructs fresh globals/guards and a fresh registered list.

Source units are `interpreter/static_lifetime_unit.cpp` and the ordinary CLI
fixtures for retry, recursive initialization, C exit order and an escaping exit
exception. The SDK member `cxc-interpreter-static-session` consumes the real
owning stream header and closes it in a registered destructor. Both CXC and CX
project source tests include that normal entry. This delivery did not run any
build, interpreter, test or verification command.
