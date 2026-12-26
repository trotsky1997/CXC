# Actual shared byte quoting in the CXC driver

S40 prerequisite only, not full Native Strict bootstrap.

The real production dev/cxc.cpp quoted() function used for the
driver configuration/plan, compile-error and capture reports,
and SDK metadata now consumes the exact existing owned string
through a counted-byte sink using the common actual
quoted_byte_runs.h engine. The previous UTF8 length wrapper is
moved without semantic replacement into driver_quoted_string.h,
using the same verified utf8_prefix_length lexical snapshot
(one four-byte maximum for a high prefix, ASCII fast path).
Valid UTF8 is copied exactly; each invalid or truncated byte
becomes one lower-case u+fffd JSON escape. Every ASCII control
uses the original six-byte u00xx form, quotes and backslashes
are escaped, NUL within counted string is not truncated.
The returned result is the real existing string owner.

The support/json_string.h raw report helper uses the common
counted-byte emitter and actual ostream.write; it retains its
raw high-byte policy (no UTF8 replacement), same unicode-all
control form and stream error state. The interpretation
encoder retains its distinct short-control policy in the
other owner's source. No fake generic stream or new serializer,
and no reinterpretation of previously preserved raw high bytes.

The direct actual fixture produces counted output via the
selected Native FILE writer: exhaustive ASCII controls 0..31,
quotes/backslash/DEL, seven valid Unicode boundary sequences,
twelve invalid byte replacements mixed with valid bytes, empty
string and separate raw policy exact output. Actual source
dependency identities, typed work, object, internal link,
target42 and matched allocation/release trace required. The
driver-level actual production plan carries control/quote/
backslash/valid UTF8 and invalid high byte through the real
planned argument; report must parse and preserve exact prior
sanitization. The actual compile report uses a Linux-native
task-owned valid UTF8 diagnostic path with quote/control
bytes to exercise real quoted JSON, stderrEncoding utf-8,
byte count and no object. This is different from the prior
invalid-filename base64 capture gate; no repeated base64 or
direct decoder proof. Ordinary only, no dynamic Strict claim.

## Actual measured result

The initial actual ordinary compile succeeded and published
28,712-byte object with real typed and dependency evidence.
The first observer then failed solely on the lexical ../../../
spelling of three actual privately included header paths
(outer 2.450772623 s). All actual source/header identities
were retained; the corrected observer resolves the exact
three paths and all selected SDK dependencies physically,
keeps the original exact lexical typed/dep input agreement,
and verifies the additional canonical input-set agreement.
No duplicate compile occurred and no elapsed value from the
initial unpublished action receipt is invented.

The remaining four audited actions passed from that retained
object (outer 2.382712398 s, inner 2.067917871 s). Typed work
3,266 walked nodes, 296 direct calls, four template instances;
27 actual input identities, 73,276 bytes, 89 probes, 26
header dependencies. Native internal linker 1.390146108 s,
13 validated objects, seven archives, 11 selected of 19
decoded members, 619 relocations, 37,024-byte output. Actual
target42 in 0.101714579 s, five check groups, 321 exact output
bytes, 19 allocation mappings and 19 matching releases.
Actual production plan returned 0 in 0.041655629 s with its
argument preserving valid UTF8 and exact prior control and
replacement escapes. Actual production compile report returned
1 in 0.223458367 s, cxc.compile.v1, valid UTF8 stderr 125
bytes, exact task-owned diagnostic path and real undeclared
name, no object. The prior binary/base64 report wasn't repeated.
All five actual traces have their single observed executable
and no alternate compiler/external connection. No full Native
Strict self-bootstrap claim.
