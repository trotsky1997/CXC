# Standalone compilation as JSON

Use `cxc --json` with a normal compilation to receive exactly one
`cxc.compile.v1` document on stdout. Object files, executables and other
named outputs keep their ordinary destinations. Compiler output that
would go to stdout or stderr travels inside the document. Preserve the
process exit status when forwarding the result. A failed compilation
still writes a result.

```sh
cxc --json -std=c++23 -c main.cpp -o main.o
cxc --json main.o -o app
cxc --json --strict -fsyntax-only jobs.cpp
cxc --json -E -P -x c++ - < input.cpp
```

`--help --json`, `--version --json`, and `--print-plan --json` keep
their existing `cxc.driver.v1` query documents. An invalid query uses
`cxc.error.v1`. A compile-time driver rejection instead uses
`cxc.compile.v1` with exit code 2 and an `error` field. `--json` by
itself has no input and produces this rejection. Only a driver switch
selects the protocol. For example, `-o --json` names an output file.

## Result

| Field | Interpretation |
| --- | --- |
| `schema`, `ok`, `exitCode` | Protocol version, successful execution and capture, and the process exit code. |
| `backend`, `standard`, `runtime` | Driver selection. The default C++ standard can be empty for C or a response file. |
| `error` | Optional message from the driver or capture layer. Compiler and linker failures retain their original output. |
| `diagnosticFacts` | Supported [front-end schema](diagnostic-facts.md) for the selected engine, or null. |
| `factsStatus`, `diagnostics` | Availability and the ordered, typed records of this invocation. |
| `stdout`, `stderr` | The two compiler output streams, encoded separately. |
| `stdoutEncoding`, `stderrEncoding` | Either `utf-8` for text or `base64` for bytes containing NUL or invalid UTF-8. |
| `stdoutBytes`, `stderrBytes` | Original length in bytes before JSON escaping or Base64 encoding. |

To recover a stream exactly, parse the document once and use its
encoding field. Escapes such as `\\u000a` are already decoded by the JSON
parser. Preserve platform line endings when writing the result.

```python
import base64
import json
import subprocess

p = subprocess.run(["cxc", "--json", "-E", "-P", "main.cpp"], capture_output=True)
result = json.loads(p.stdout)
assert result["schema"] == "cxc.compile.v1" and result["exitCode"] == p.returncode
for key in ("stdout", "stderr"):
    value = result[key]
    data = (value.encode("utf-8") if result[key + "Encoding"] == "utf-8"
            else base64.b64decode(value, validate=True))
    assert len(data) == result[key + "Bytes"]
```

A missing document, a broken pipe or a terminated process is an
invocation failure. Abrupt termination by a signal, `_exit`, or an
operating-system failure can prevent cleanup and reporting.

## Semantic evidence

An available hosted C++ front end supplies its actual diagnostic events.
The driver checks complete UTF-8 JSON Lines with the producer's schema,
event prefix and compact value grammar before embedding them. It does
not interpret rendered messages as compiler facts. Warning settings,
diagnostic depth and buffering still control which events exist.
A linker failure can have a nonzero exit code, a nonempty `stderr` and
an empty `diagnostics` array. Treat strings as untrusted text, including
terminal control sequences and source paths.

| `factsStatus` | Meaning |
| --- | --- |
| `captured` | The front end wrote a valid stream. A clean translation can yield an empty array. |
| `native`, `unavailable` | The native engine or an older hosted SDK has no matching producer. |
| `external` | The caller supplied `-fcx-diagnostic-facts=PATH`. The caller retains ownership of that file. |
| `response-file`, `end-of-options` | The driver left an opaque argument list alone. |
| `non-cxx`, `no-input`, `multiple-inputs` | The driver could not identify a single eligible input for a private facts file. |
| `not-produced` | The requested front end never opened the private file, as can happen on a GNU driver failure or dry run. |
| `invalid` | The private stream was unreadable, truncated or outside the expected grammar. |
| `driver-error` | The driver could not set up or complete output capture. |

When the status differs from `captured`, the diagnostics array is empty.
The original streams remain the source of truth for unstructured output.
Verbose commands and dry runs can display the private option and path.
CXC removes its own temporary files before writing the document. Optional
diagnostic streams do not change the recorded object paths covered by the
[object regression matrix](diagnostic-facts.md).

## Execution and tests

GNU/Linux with glibc keeps both linked compiler entry points in process.
It redirects stdout and stderr to independent files and transfers ownership
of the request and descriptors to one `on_exit` callback. This handles
ordinary returns and the GNU driver's direct exits from options such as
`-dumpmachine` and `-dumpspecs`. The callback flushes C and C++ streams,
restores descriptors, reads the captured bytes, cleans up and reports
once. It does not call `exit`.

The Windows CRT lacks that status callback. The driver uses
`GetModuleFileNameW` to identify its absolute executable path and
`CreateProcessW` to run the same binary with only the recognized JSON
switches removed. CRT quoting preserves empty arguments, spaces, quotes and
backslashes. The handle list passes only standard input and the two
capture files. No shell interprets the arguments. Each run uses a private
directory. The driver waits for completion and holds the captured bytes
in memory when encoding the final result. Other platforms report that
this compilation protocol is unavailable.

Run the [protocol tests](../sdk/tests/compile_json.py) with a hosted
CXC binary. Omit `--require-facts` to test an older bootstrap front end.

```sh
python3 -I sdk/tests/compile_json.py --cxc "$CXC_HOME/bin/cxc" \\
  --require-facts --json /tmp/cxc-compile-protocol.json
```

```powershell
python -I sdk/tests/compile_json.py --cxc "$env:CXC_HOME\bin\cxc.exe" --json compile-protocol.json
```

The suite compares decoded streams and exit codes to ordinary invocations,
runs the linked program, checks object bytes, tests failures in separate
phases and sends concurrent inputs with distinct markers. It also tests
raw non-UTF-8 bytes, non-ASCII source paths, quoted arguments, both
compiler engines and large simultaneous output streams.
