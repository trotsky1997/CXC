# Native interpretation and the scalar REPL

This source tree has two execution components. `cxc-interpreter` consumes the
actual typed LowIR Program model. `cxc-repl` provides a persistent scalar session
with its own bounded expression parser. The REPL is a supported language subset;
it does not submit a complete C++ translation unit to the compiler frontend.

The normal CXC invocation continues to compile. Explicit interpretation uses the
linked native C or C++ frontend to emit LowIR into a private temporary directory, then
starts the interpreter beside the selected compiler. That path does not emit a
machine-code object or executable.

```text
cxc --interpret main.cpp
cxc --mode interpret --json main.cpp
cxc --interpret --json main.cpp implementation.cpp
cxc --interpret --interpret-entry calculate entry.cpp
cxc --interpret --json main.c
cxc --interpret -std=c11 --interpret-entry add --interpret-arg i32:20 --interpret-arg i32:22 arguments.c
cxc --interpret --interpret-argv --interpret-program-name demo --interpret-program-arg "two words" argv.c
cxc --interpret --interpret-max-steps 2000 main.cpp
cxc --interpret --print-plan --json main.cpp
cxc repl
cxc repl --jsonl --script session.cxr
```

The source entry accepts one to 256 same-language native C or C++ translation units and an exact LowIR
symbol, defaulting to `main`. A bare `.c` input in interpret mode selects C23.
Explicit `-std=c90`, `c99`, `c11`, `c17`, `c23` and their GNU dialects select the
real C frontend. Explicit language and standard selections must agree. A non-main
C++ symbol can be mangled; use its actual emitted symbol or an `extern "C"`
entry. C functions retain their C names.

`--interpret-arg KIND:VALUE` can be repeated to supply explicit scalar function
parameters. The values enter the same `Engine.run(entry, args)` call as LowIR
component arguments. Kinds are `i1`, `i8`, `u8`, `i16`, `u16`, `i32`, `u32`, `i64`,
`f32` and `f64`; integer values are decimal and `i1` also accepts `true`/`false`.
At most 256 arguments are accepted. Out-of-range integers, non-finite float
inputs, parameter-count mismatches and exact type mismatches return errors. No
implicit numeric conversion is performed at this entry boundary.

The separate explicit `--interpret-argv` mode accepts C/C++ `main(int, char**)`
or an exact named entry with the same fixed LowIR `(i32, target ptr) -> i32`
signature. Each repeatable `--interpret-program-arg TEXT` supplies one ordinary
string. `--interpret-program-name TEXT` overrides `argv[0]`, which defaults to
the source filename. Empty, space-containing and dash-prefixed strings are
preserved, with at most 256 additional arguments. These options require argv
mode and cannot be combined with typed `--interpret-arg` values.

Argument strings are writable NUL-terminated interpreter allocations. The argv
table uses the actual 4-byte or 8-byte target pointer width and symbolic address
cells, including the terminal null pointer at `argv[argc]`; no host pointer is
materialized. Table and string allocations count against existing memory byte
and object limits. They live through startup, entry and finalizers, then are
released on success or failure. Repeated calls create fresh generations rather
than retaining the previous arguments. The supported layouts use little-endian
interpreter memory. Environment arrays, host pointers, native linking and foreign
libraries remain unavailable. Multiple translation units are lowered separately
and consumed by the existing merged LowIR reader; the first source supplies the
default program name. See [multi-source and explicit IO](interpreter-multi-source.md)
for planning, ownership and supported source-set boundaries.

Cpp2 source interpretation uses CX's existing built-in cppfront translation and
hosted Strict precondition before sending generated C++ through this native
frontend. The CXC driver itself does not parse Cpp2 here. Unsupported instructions,
runtime helpers or host calls produce explicit interpreter errors.

`--interpret-entry` selects the entry. The source driver forwards
`--interpret-max-steps`, `--interpret-max-depth`, `--interpret-max-memory`,
`--interpret-max-objects`, `--interpret-max-output` and `--interpret-max-input` to the execution component.
Each accepts a nonnegative integer; zero is an actual zero budget. Output or
emission-stage overrides, link flags and cross-target execution are rejected.
The selected native frontend retains its existing safety-mode restrictions.

The separate LowIR entry is useful when a producer already has typed IR:

```text
cxc-interpreter --json --entry main program.lowir
cxc-interpreter --json --entry add --arg i32:20 --arg i32:22 arguments.lowir
cxc-interpreter --json --argv --program-name demo --program-arg "(" argv.lowir
cxc-interpreter --max-steps 1000 --max-depth 32 program.lowir
cxc-interpreter --max-memory 65536 --max-objects 128 --max-output 1024 program.lowir
cxc-interpreter --json -
```

Files are read by the existing LowIR text reader. Its structural and semantic
checks remain part of ordinary input consumption. This command does not provide
an unchecked reader. `-` means one stdin LowIR unit and cannot be combined with
other units. A successful execution reports the returned value and exits zero;
the returned integer is a value, rather than a native process exit status.
An execution or input error exits one, and an invocation error exits two.

The component uses `--argv`, `--program-name` and repeatable `--program-arg` for
the same owned program arguments. Without an explicit program name it uses the
first LowIR input filename, or `<stdin>`. The source driver supplies its original
source filename, so the private temporary LowIR path never becomes argv[0].

Execution uses bounded interpreter allocations and symbolic addresses. Supported
global data and startup/finalizer tables use the actual Program metadata. The
memory helpers `memcpy`, `memmove`, `memset`, `memcmp` and `strlen` operate on
interpreter objects. Explicit host I/O includes `putchar`, `puts`, `getchar`,
bounded byte/line input and byte/string output imports declared in
`<cx/interpreter_io.h>` (or the C++ `.hpp` wrapper). Owning memory streams operate
only on copied interpreter bytes. These services do not open arbitrary host files, load a foreign library or expose
an arbitrary host pointer. These facilities cover a subset of C++ runtime
semantics. Threads, a general exception runtime, arbitrary native ABI calls and
all LowIR instruction families are not implied by this interface.

Frontend-lowered C++ exceptions support exact RTTI, `catch (...)`, and unique
public non-virtual class-base catches with an actual adjusted reference. The
complete payload is retained for destruction and rethrow. Virtual-base
adjustments and pointer qualification/base conversions remain unsupported; see
[class exception references](interpreter-class-catches.md) and the SDK's
`interpreter-owned-session` normal application example.

Explicitly typed symbolic function-pointer calls now share direct calls'
argument, exception and execution-budget paths. Basic native new/delete roles
use the owned interpreter heap. This connects ordinary C callbacks and the
freestanding SDK function owner's real invoke/clone/destroy table; see
[callback and allocation coverage](interpreter-callbacks.md).

Function-local static objects use the emitted target-width guard and real
`atexit` calls. Successful construction registers reverse-order destruction,
failed initialization can retry, and recursive initialization reports an error.
The implementation is for one executor thread; see
[local-static lifetime coverage](interpreter-static-lifetime.md).

Non-JSON execution uses inherited stdin/stdout. JSON execution disables program
stdin and captures program output separately, so user output cannot corrupt a
result record. The `cxc.interpret.v1` object has `mode: "interpret"`, `ok`, typed
`value`/`result`, actual typed `arguments`, the instruction count, and `stdout`.
`argumentMode` is `typed-scalars` or `argv`; the latter also records the input
`argc` and `argv` strings. The recorded strings are inputs, rather than a snapshot
after any program modification. `stdoutBytesHex`
preserves exact output bytes; the text field preserves valid UTF-8 and replaces
malformed sequences. Partial output is retained when execution fails. Non-finite
floating values are represented as strings, while `result.bits` keeps their
stored scalar payload.

Errors carry their actual category, symbol/instruction ids and available typed
debug locations, including an owning `location.file` when actual source metadata
is present. Unknown fields are null. A LowIR parser or frontend diagnostic
string is retained as a message or raw diagnostics; text is not parsed to invent
structured coordinates. SIGINT requests cancellation between interpreter
instructions. The instruction/call/output/memory budgets are independent of an
external process timeout.

The REPL accepts expressions, typed scalar declarations, assignment and typed
functions with one return expression. Supported declaration spellings include
`int`, `long long`, `float`, `double`, `bool` and inferred `auto` variables.
Functions and variables remain available until reset; function calls use the
current session variables and have recursion/call limits.

```text
int total = 7;
int twice(int value) {
    return value * 2;
}
total = total + 14;
twice(total)
:vars
:functions
:history twice
:reset
:quit
```

`cxc-repl --eval EXPRESSION` evaluates one cell. `--script FILE|-` reads session
cells, including multiline function definitions. `--jsonl` emits one
`cxc.repl.v1` object for each completed cell or session command. A rejected cell
does not commit its declaration or assignment. Explicit scripts return a failure
status if any cell fails; a live stdin session reports recoverable cell errors
and remains open. An incomplete final cell is an error.

`:history [prefix]` reads the Session's bounded history, newest first, with up to
128 matching entries. Accepted values and rejected error categories are retained;
the command reports retained entry/byte counts. `:reset` clears values, functions
and history. `:cancel` discards pending multiline input only; it does not promise
preemption of a running scalar expression. `:help`, `:vars`, `:functions`,
`:quit` and `:q` use the same session. The REPL does not support project imports,
modules, arbitrary statements, host calls or type-only compiler queries.

The source build entries are `make -C dev interpreter-components`, the separate
`cxc-interpreter` and `cxc-repl` targets, and workspace packages
`sdk/packages/interpreter` and `sdk/packages/repl`. Interpreter objects use C++20
and a separate object directory; normal frontend object flags are unchanged.
Windows entries use Unicode argv. `install-interpreters` stages the two components
under the explicit `INTERPRETER_INSTALL_DIR` and refuses existing component
destinations. Complete SDK publication continues through its existing owning
assembly path; this source addition does not mutate an existing sealed SDK.
The driver expects both components beside the installed CXC executable.

Unit sources are listed in `CXC_INTERPRETER_UNIT_SOURCE_IDS`; the optional
`cxc-interpreter-unit` link target uses a caller-provided GoogleTest installation.
It is not part of `all` and does not run tests. `dev/tests/interpreter_cli.py`
contains explicit future CLI cases and fixed micro fixtures. These sources and
entries were added without compiling or executing components or tests.
