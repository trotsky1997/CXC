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
