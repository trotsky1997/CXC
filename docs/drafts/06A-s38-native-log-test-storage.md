# S38 actual Native Strict log/test storage representation

The ordinary bounded logger actually uses public NativeLogSlotStorage
(int[4]) for its sequence metadata; the bounded native test case
actually uses public cx::test::NativeTestResultStorage (unsigned int[4])
for result counters. A direct representation witness includes both
actual public headers, creates exact fully initialized local I32 and
U32 arrays, and checks literal reads/writes on both. Expected physical
closure eight exact regions, ten stores and four loads, six source
bounds, verified LowIR/machine/object/ABI, actual internal link/run42.
The existing released Native compiler fixed-array proof is sufficient;
no new CXC production code, scope, or runtime installation.

Actual precise negative uses of the public aliases: test result upper
and lower literal out-of-bound access (CX3001 definite), unknown
runtime index (CX3003 unsupported), incomplete explicit initialization
(CXN0001 unsupported), local element reference escape (CX2004
definite), logger literal upper bound (CX3001 definite). No object
may publish for these sources.

This witness is not a general proof of structured logging, sink
mutation, dynamic callbacks, test runner execution, or report
serialization. Those ordinary bounded Native implementations have
their own real unit/algorithm transactions and output tests.

Actual first-candidate observations follow.

## Actual first-candidate observations

The existing released SDK compiler passed all nine actual observations
on the first candidate in the dedicated development container:
1.041733987 s wall time. Compile 158541305 ns, internal link 129755675 ns,
and executable 6873462 ns (exit 42).

The accepted summary records exactly two array alias/layout/lifetime
checks each, six bounds checks (four read and two write), eight physical
array regions, eight total object memory regions, four physical field
reads and ten field writes. Byte regions/checks are zero. The actual
CFG has 50 nodes, 49 edges and 68 node-work steps; 28 machine instructions,
123 machine-code bytes, and all LowIR, machine, ELF object and ABI
validations succeeded. No unsafe or error diagnostics. The physical
object is 2168 bytes. Internal cxclinker accepted two objects and the
one installed minimal SDK archive; decoded two archive members,
selected zero. Ten input relocations, validated inputs/image and
4096-byte executable. No new compiler/runtime build.

All six negative compiles returned 1 and did not publish an object.
Actual source diagnostics (line:column) were upper test index CX3001
4:10, lower CX3001 4:3, unknown dynamic CX3003 4:10, partial initializer
CXN0001 3:3, local element reference escape CX2004 4:10, and logger
upper CX3001 4:10. Only dynamic and partial were marked unsupported;
the other four were definite errors. This proves the direct selected
storage representations, not the complete ordinary logging/testing
implementations or arbitrary dynamic access.
