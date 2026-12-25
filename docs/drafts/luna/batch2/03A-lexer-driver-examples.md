# Luna batch 2 / 03A: lexer and ordinary driver examples

Status: source-ready, pending execution with a real native CXC executable.

## Contract under test

The fixture uses the existing ordinary native driver entry point, with no
private lexer API or fabricated output schema:

```text
cxc --backend=native --compile-device=cpu -E -P good.cpp
cxc --backend=native --compile-device=cpu -fsyntax-only good.cpp
cxc --backend=native --compile-device=cpu -fsyntax-only bad.cpp
```

The positive source contains ordinary identifiers, an integer literal, a
string literal, comments, and punctuation in a small declaration/function.
The negative control has an unterminated string literal.  The observable
contract is deliberately narrow: the positive preprocessing command exits
successfully and emits the declaration without the comment or macro spelling;
the positive syntax-only command succeeds; the negative syntax-only command
fails and emits a diagnostic.  No runtime, object, ABI, or complete language
claim is made.

## Test entry point

```text
python3 tests/luna_b2_03a_lexer_driver_examples.py --compiler PATH/TO/cxc
```

The test creates temporary sources and checks only the real executable's exit
status, stdout, stderr, and preprocessed text.  It has not been run in this
draft.  The exact pending command is the command above once a compatible
native CXC executable is available; this worktree does not claim that one is
currently available or simulate its result.



## Actual scoped cloud acceptance

Actual unchanged Luna fixture on genuine current cxc-backend-selection exit0: native CPU -E -P retained string/token and dropped comment; ordinary syntax-only positive exit0; unterminated token rejected exit1 with invalid-token diagnostic. Only this lexer/driver syntax scope, no runtime. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
