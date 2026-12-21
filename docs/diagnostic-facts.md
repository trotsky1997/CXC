# C++ diagnostic facts in hosted CXC

The optional `-fcx-diagnostic-facts=PATH` front-end flag writes UTF-8 JSON
Lines for one C++ translation unit. It works with normal terminal output,
SARIF and Strict. It needs no plugin, language extension or consumer
library. Allocate a fresh private path for each front-end invocation.
CXC opens it in binary write mode, truncating any previous contents.
A clean compilation produces an empty file. The exit status remains the
authority for success. A driver rejection, linker error or failure before
C++ initialization can leave the stream absent or incomplete.

```sh
cxc -std=c++23 -fsyntax-only -fcx-diagnostic-facts=jobs.jsonl jobs.cpp
cxc -std=c++23 -fsyntax-only -fcx-diagnostic-facts=steps.jsonl \
  -fdiagnostics-add-output=sarif:version=2.1,file=steps.sarif steps.cpp
```

The build uses [patch 11](../sdk/patches/11-gcc17-diagnostic-facts.patch)
and the [front-end extension](../sdk/gcc/cxc-diagnostic-facts.inc).
The SDK's `share/cxc/gcc-source.json` records these inputs in `patches`.
This lets a packager identify the extension without compiling a probe.
A driver that links GNU option parsing must be rebuilt along with
`cc1plus`. The compiler does not start a second formatting pass.

## Record contract

Each object has `schema = "cxc.diagnostic-facts.v1"` and
`kind = "diagnostic"`. Consumers should accept new optional fields, check
the schema and keep the original diagnostic text available as a fallback.

| Field | Meaning |
| --- | --- |
| `ordinal`, `groupIndex` | One-based order in the stream and GCC's current diagnostic group. Group index restarts at one. |
| `severity` | Effective `error`, `fatal`, `warning` or `note` after GCC warning policy. |
| `location` | GCC caret location at the macro expansion site. Unknown locations are null. |
| `start`, `end`, `endInclusive` | Primary GCC source range when available, in the same point format. The final byte is included. |
| `message`, `messageSource` | Already rendered message body. When present, the source is `sarif` in preference to `text`. |
| `option`, `optionId` | GCC option spelling, including promotion to `-Werror=…` where applicable, and build-specific option index. |
| `formatId`, `cwe` | Untranslated GCC format string on builds without NLS, and CWE number when GCC supplies one. |
| `instantiations` | Current GCC C++ template instantiation stack, innermost first. |
| `facts` | Typed witnesses attached to this specific diagnostic. Empty when unavailable. |

A point has `file`, `line`, `column`, `columnUnit = "byte"` and
`system`. Positive line and byte columns are one-based. A column of zero
means GCC lost column precision. A path can be relative, virtual, or set
by `#line`. The system bit comes from the GCC line map. Neither a reported
path nor its system bit establishes whether a file is safe to modify.
Validate paths, ranges, and the current source before suggesting edits.

The dispatcher visits each accepted unbuffered C++ diagnostic once after
its sinks finish. Rejected warnings, speculative buffered diagnostics and
suppressed notes have no record. A speculative diagnostic that later
appears through a buffer flush is outside this hook. Internal errors, driver
messages and output written directly to a stream are also outside the
contract. A depth limit can prevent GCC from diagnosing a failed concept
atom. Absence of a witness carries no inference about the failed condition.

The [sink adapter](../sdk/gcc/cxc-diagnostic-sink.inc) copies the bytes
the sink has just rendered. It strips an exact known text prefix and
observes the message before separate warning-option or excerpt printing.
GCC controls quoting, wrapping and localization. Text color and URL
sequences can survive JSON decoding. Treat all decoded strings as
untrusted data and escape controls before rendering. Invalid host byte
sequences in strings become U+FFFD. A format string can change across GCC
versions and must never be evaluated as a format supplied by the consumer.

## What the front end knows

Each frame contains a request `location` and `substitution` flag. Depending
on the GCC entity, it may include a `declaration`, `name`, `owner`, `type`,
`signature`, parameter spellings and `templateTypes`. Type arguments keep
their zero-based index in the GCC argument vector. Packs and non-type
arguments can be absent. The template backtrace limit controls text
display independently of the available stack.

For a function, `parameters[i]` and `parameterFacts[i]` describe the same
user parameter. Its `binding` is `value`, `&`, `const&`, `&&` or `const&&`.
A reference can have a `referredType`. A const lvalue reference can carry
a `deletedCopy` descriptor with the signature, owning type and declaration
of an already-deleted copy constructor found in the complete type.
This is a property of that parameter type. It does not establish that a
particular failed operation selected the deleted constructor.

For resolved user template calls, a frame may also include `arguments`.
The front end pairs the callee declaration ID with the expansion point
and saves source coordinates and direct variable names before use of the
callee can trigger instantiation. It discards ambiguous matches. A direct
variable or parameter can have `name`, `declaration` and `const`. A compound
expression such as `*ptr` may have only a location. This index holds
copied strings and GCC location IDs until the end of the translation unit.
It is allocated only on request.

For example, the fixture with `jobs.push_back(job)` exposes the call site
in the `push_back` frame, an argument named `job`, a selected
`const std::unique_ptr<Job>&` parameter and its deleted copy constructor.
The primary failure can be in a system-header `construct_at` call.
Whether the program can surrender `job` requires a separate analysis of
subsequent uses, aliases, constness and intended ownership.

[Scoped typed witnesses](../sdk/gcc/cxc-diagnostic-api.inc) attach to
specific GCC reporting sites. Each witness is consumed at most once and
only for a matching diagnostic category.

| Fact kind | Additional evidence |
| --- | --- |
| `conversion` | The available `actualType` and `expectedType` at the conversion, plus the callee when known. |
| `deleted-copy`, `deleted-function` | Directly diagnosed deleted overload. Boolean `constructor` and `assignment` distinguish operations. A deleted move is not classified as a copy. |
| `constraint` | A failed constraint context, a false atom with `evaluatedTo = false`, or an invalid expression requirement with `invalidRequirement = true`. Some have `expression`, `concepts`, and template bindings. |

Other overload failures may have only their original message and stack.
The observer does not request extra template instantiation, replay
suppressed diagnostics, infer ownership, or propose a source edit.

## Reproduce the checks

```sh
python3 -I sdk/tests/diagnostic_facts.py --cxc "$CXC_HOME/bin/cxc" \
  --json /tmp/cxc-diagnostics.json --cpp 23
python3 -I sdk/tests/diagnostic_facts.py --cxc "$CXC_HOME/bin/cxc" \
  --json /tmp/cxc-diagnostics-full.json --cpp 29 --safety-corpus
```

The [test](../sdk/tests/diagnostic_facts.py) uses temporary directories,
compares exit status, stdout, stderr and any Strict report byte for byte
with the switch off and on, and parses every record. `--cases DIR`
adds separate syntax-only compilations of the directory's `*.cpp` files.
`--safety-corpus` compares the existing Strict fixtures in syntax-only
mode. The original Strict execution tests remain independent.

The object matrix compares the same translation unit with neither
output, facts alone, added SARIF alone and both outputs. It covers
`-O0 -g`, `-frecord-gcc-switches`, their combination and deterministic
`-flto` with a fixed random seed. The two side-output options carry
GCC's `NoDWARFRecord` flag. The LTO writer also skips the additional
diagnostic sink. The C++-specific facts option is already excluded by
the LTO front-end filter. The exclusions leave other recordable compiler
options intact. Other path-bearing options and other sources of
nondeterminism must be handled independently.
