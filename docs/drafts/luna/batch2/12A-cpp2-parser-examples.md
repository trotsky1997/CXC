# 12A — Cpp2 parser examples (source-ready)

Status: draft, pending execution with a built public `cppgm` executable.

This is a small reader-facing syntax contract, not a new Cpp2 parser claim. The
examples use syntax already represented by the existing parser and its ordinary
syntax-only driver path. The parser owns acceptance/rejection; lowering and
runtime behavior are deliberately outside this fixture.

## Positive control

```cpp
template<class T> struct Box { T value; };

int choose(int input) {
  if (int value = input; value > 0)
    return value;
  return 0;
}
```

Observable contract: syntax-only compilation exits zero. The declaration,
function body, condition declaration, and return statements are all ordinary
source constructs handled by the existing parser. No executable is produced and
no runtime result is asserted.

## Negative control

```cpp
int malformed(int input) {
  if (input > 0) return input
  return 0;
}
```

Observable contract: syntax-only compilation exits nonzero and emits a
diagnostic because the first return statement lacks its semicolon. The test
checks the exit status and that stderr is non-empty; it does not match a
diagnostic wording that is not part of the source-facing contract.

## Pending command

From the repository root, after building the public compiler executable:

```sh
python3 tests/luna_b2_12a_cpp2_parser_examples.py --compiler dev/cppgm
```

At draft creation no public executable was supplied or run, so there is no
actual compile, parse, lowering, or runtime result to report. The runner keeps
this pending state explicit and refuses to substitute a mock or host compiler.


## Actual scoped cloud acceptance

Actual unchanged fixture exit0: ordinary current CXC C++ template/if-init syntax-only positive exit0, malformed missing semicolon rejected exit1. The source is ordinary .cpp and therefore this is parser-boundary acceptance only, not Cpp2 syntax, translation or runtime claim. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
