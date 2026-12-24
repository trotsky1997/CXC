# Native multi-source interpretation

The normal driver accepts one to 256 explicit, same-language C or C++ translation
units:

```text
cxc --interpret --json main.cpp implementation.cpp
cxc --interpret --json -std=c23 main.c implementation.c
cxc --interpret --plan --json main.cpp implementation.cpp
```

Each source enters the linked native frontend separately with `--emit-lowir`.
Its private LowIR output is kept alive until the existing `cxc-interpreter`
component finishes reading and executing the merged program. No machine-code
emitter or native link stage is used by this path. If any lowering fails, later
sources and the execution stage are skipped. The returned lowering error names
that source and retains its captured compiler diagnostics. Already-created
outputs are removed when their owner is destroyed on success or failure.

`--plan` (also `--print-plan`) returns the per-source frontend commands and the
interpreter invocation without creating temporary materials or invoking either
stage. JSON keeps `frontendArgv` as the first command for existing consumers and
adds `sourceCount`, `language`, and `frontendCommands`. The command operands in
`interpreterArgv` include every private LowIR output in source order.

Include paths, macros, and other supported frontend options apply to every
translation unit; option operands are preserved even if they end in a source
suffix. An explicit global `-x c` or `-x c++` can select the language. Mixed
inferred languages, position-dependent language switches, duplicate identical
source operands, response files, stdin source, output overrides, target overrides
and native link options return explicit invocation errors. The interpreter
remains the existing partial typed LowIR execution model: accepting a set of
translation units does not promise every C++ language feature, native library
dependency, module or arbitrary external function.

Owned program argument mode still uses `--interpret-argv`; the default `argv[0]`
is the first source's basename. Explicit scalar entry arguments keep their
previous separate `--interpret-arg KIND:VALUE` mode.

## Explicit byte input and in-memory streams

Interpreted source can include `<cx/interpreter_io.hpp>` for these imports:

- `cx_read_bytes(void*, size_t)` writes raw bytes into a valid symbolic buffer,
  stops on EOF, and returns the count without adding a NUL. The complete requested
  destination range must fit before the first callback is consumed.
- `cx_write_bytes` and `cx_write_string` use the existing bounded output callback.
- `cx_memory_stream_open/read/write/seek/tell/close` operate on owned interpreter
  memory. Open copies initialized source bytes; mode 0 is read-only and mode 1 is
  read/write. Handles and lengths use explicit uint64 values on both target pointer
  widths. Seeking uses signed int64 offsets and origins 0/1/2. A write beyond the
  old end zero-fills the hole. EOF returns zero, close releases storage, and any
  closed or previous-execution handle is rejected. Failed writes leave stream
  contents and position intact. The execution's memory byte/object limits bound
  stream storage/handle count as well as the separate symbolic-memory model.

`--interpret-max-input N` forwards the shared raw input budget to
`cxc-interpreter --max-input N` (default 16 MiB). `cx_read_bytes`, line input and
`getchar` consume the same budget. Exhaustion or a callback fault returns an
interpreter error; a prefix already read remains in symbolic memory. This import
does not open or discover host files. Ordinary non-JSON CLI interpretation inherits
program stdin, with binary stdin/stdout mode on Windows so NUL, CR/LF and byte 255
are preserved. JSON mode continues to reject program stdin and retains captured
output in its existing text and hex fields.

`wcstok` is handled by the ordinary Engine external dispatch with a symbolic
`wchar_t**` save cell. It supports independent, interleaved scans, code-unit
delimiter sets, and empty delimiter sets. The normal interpreter wide-character
ABI currently uses 32-bit units, matching its existing wide function subset.
The reusable helper also accepts explicit 16-bit units; that does not establish
a whole-program `-fshort-wchar` mode.

Source-only unit coverage is registered in the existing interpreter gtest target.
The independent input-planner source has an explicit build-only Make target
`cxc-interpreter-input-plan-unit`. Driver integration source cases and fixtures
live in `dev/tests/interpreter_cli.py` and `dev/tests/fixtures/interpreter`.
No build or test execution accompanied this implementation.
