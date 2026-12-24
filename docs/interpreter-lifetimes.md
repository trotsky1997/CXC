# Interpreted C++ object lifetime and exceptions

The native CXC frontend remains the source-language authority. Its normal
`--backend=native --emit-lowir` output carries construction guards, reverse
destruction chains, handler regions and source locations. `cxc-interpreter`
now executes these regions instead of rejecting a function when it encounters
its first `eh_try` or `eh_cleanup`.

The normal CX consumer is `cx run --mode interpret source.cpp`; a single-source
project may select the same route with `[execution] mode = "interpret"`.
This path lowers ordinary source and interprets the resulting LowIR. It does
not generate a native program or call the host's C++ exception runtime.
The CX source-entry command requests frontend source locations with `-g`;
later explicit frontend flags keep their usual precedence.

The first supported exception subset has identical RTTI catches, fundamental
nonmatches, `catch (...)`, nested catches, `throw;`, and exact pointer catches.
Exception payloads own bounded interpreter memory. `__cxa_begin_catch` yields
the payload address, or the stored pointer for a pointer exception.
`__cxa_end_catch` runs the frontend-selected complete destructor and releases
the payload when the last handler ends. A rethrow keeps the payload alive
through the inner handler's cleanup. Destructor entries can use the frontend's
typed equivalent-entry and object-alias facts.

The dynamic region stack uses the same vocabulary as the native exception
region model. Entering a landing activates its record; reading `exception`
retires an active try record, while a cleanup record remains until `eh_end`.
A targetless cleanup marks that distinction explicitly. Propagation skips
already active records and enters the next enclosing landing. Consequently
automatic objects, constructed array prefixes and completed members are
destroyed by the frontend's existing chains, in their specified order. The
interpreter does not infer object lifetime by reading source text.

An exception escaping the entry returns `uncaught_exception` with the original
throw's symbol, instruction and available source location. A lowered
`std::terminate` call, including a second exception escaping an unwind
destructor, returns `terminated`. Escaping a typed `noexcept` function boundary
also returns `terminated` and cannot be taken by an outer C++ catch. Neither
invokes host termination. Budget,
cancellation, invalid-memory and unsupported-instruction failures stay
interpreter errors and are not catchable C++ exceptions.

Derived/base adjustment, pointer qualification conversions, exception filters,
raw LowIR `throw`, RTTI dynamic casts and implicit-selector landing tables are
outside this subset. A catch that would require class or pointer adjustment
reports `unsupported`; it is not silently treated as a nonmatch. Normal C++
lowering supplies explicit clause selectors. Code and external RTTI addresses
are opaque symbolic identities: they can be copied through interpreter pointer
cells but cannot be read as data or converted into host addresses.

Source tests are in `dev/src/interpreter/exception_state_unit.cpp` and
`exception_engine_unit.cpp`, registered in `dev/frontend_source_sets.mk`.
Ordinary C++ fixtures consumed by the existing CX interpreter command tests are
in `tests/fixtures/interpreter-lifetime-project` of the CX development tree.
They cover scope transfers, nested rethrow, partially constructed members and
arrays, exception-object destruction, exact pointers, catch-all, uncaught
diagnostics and termination while unwinding. This change only authors source;
no compilation or test execution has been performed.
