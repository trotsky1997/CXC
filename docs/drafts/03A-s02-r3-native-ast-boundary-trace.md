# S02-r3 Native structural AST boundary and source positions

The PA5 structural parser is a separate contract from typed local borrow
admission. This independent runner uses the actual Native CXC Linux CPU
entry and existing PA5 grammar examples, not a new parser or a Hosted
frontend. The original `100-binary-precedence.t` expression is repeated
2048 times as a fixed source workload; every ordered multiplication and
left-associative addition subtree is checked. C++23
[expr](https://timsong-cpp.github.io/cppwp/n4950/expr) specifies the grammar
and grouping. Real `--stats` counts consumed tokens, speculative
checkpoints/rewinds, peak token window, parser nesting, arena bytes and RSS;
the input-relative work bounds are not wall-clock benchmarks or historical
baselines. None of these structurally parsed expressions is executed.

The parser derives a byte-based recursion budget from the actual
RLIMIT_STACK. The runner restricts only its child compiler processes to
a 2 MiB stack (thus 1 MiB parser budget), admits a valid 64-level
parenthesized operand, proves its shape and peak nesting, and diagnostically
rejects a 16384-level operand instead of accepting partial syntax or crashing.
This is a concrete resource boundary not a universal maximum source depth;
frame sizes vary by build and construct. With a valid first translation
unit and resource-rejected second unit, neither a new AST nor a changed
existing real AST may be published.

The source-location controls diagnose the actual erroneous token in an
included header and a `#line`-remapped file at exact file, line and column.
C++23 [cpp.line](https://timsong-cpp.github.io/cppwp/std23/cpp.line) distinguishes
presumed source coordinates from physical file names. These are diagnostic
start coordinates; the text AST view does not expose arbitrary node span
endpoints. No semantic editor-facts or later dependency scanning API is used.

A directly legal goto/label pair (PA5 `100-switch-try`; see
[stmt.goto](https://timsong-cpp.github.io/cppwp/stmt.goto)) appears in the
structural AST but falls outside S02's narrowly admitted Native Strict
proof. The exact goto source point must be rejected by that safety gate
and never produce an object. A structural AST is not permission to execute
unproved code. No aggregate, library, module/BMI, GPU or future-stage test
is implied.

Reproduction on the exact S02-r3 native compiler from this source:

```sh
python3 dev/tests/native_s02_r3_ast_boundary_trace_cli.py \
  --compiler /path/to/cxc --strace "$(command -v strace)" \
  --audit-log /path/to/ast-exec-evidence.log
```

The alternative explicit `--without-process-audit` executes all
resource/structure/diagnostic/Strict artifact gates while leaving execve
audit unverified (for example, cloud ptrace is denied by the platform).
The actual separate WSL strace path must verify that no foreign executable
was attempted before claiming audited Native-only execution.

Exact S02-r3 cloud Native invocation passed all resource, structure and
diagnostic checks (exit 0). All 2048 ordered expression subtrees were
observed, with 16402 tokens, peak token window 4096, 2054 checkpoints,
2049 rewinds, peak nesting 4 and 2097152 arena bytes. The admitted 64-level
operand produced all 64 parenthesized-expression nodes and peak nesting 130.
The 16384-level input was rejected with a controlled diagnostic at
depth-over.cpp:1:1136 in both transactions; that reported position is
specific to this build's frame sizes and the test's child stack limit.
The included and presumed syntax error coordinates were broken.hpp:3:28
and virtual-structure.cpp:73:28. The legal goto AST was emitted, but
the actual Strict object compile rejected its exact point
unsupported.cpp:2:3 [CXN0001], leaving no object. The cloud's process audit
was explicitly not observed; the separate permitted actual WSL strace
run is the remaining no-foreign-exec audit gate.
