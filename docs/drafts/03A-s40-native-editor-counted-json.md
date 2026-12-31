# S40 CP27 actual editor facts counted JSON output

Actual inner cppgm source needs the editor facts file path;
existing serializer PrintEditorFacts used ostream and an
ostringstream to stage observation JSON while interning
types. Unit/lexical header is independent of observation
rendering. Emit the same header before observation loop,
stream identical rows directly to borrowed DumpOutput,
then actual interned types/entities/inlays/noexcept/scope
and shape rows in existing order. No intermediate
observation string or subsequent copy; every counted write,
type/location and quote helper checks and propagates failure.
File transaction owned by real caller; stdout retains usual
partial emission on failure. No fake stream API.

Existing shared counted quote engine gets one distinct exact
short_json_controls mode (b/f/n/r/t) preserving editor raw
high bytes, remaining control Unicode escapes and JSON
field bytes; previous byte modes unchanged. Native typed
facts uses the same quote helper while its separate real
streambuf writer remains unsupported Native (not silently
broadened). Existing internal editor quote unit uses actual
owned string instead of ostringstream. Direct actual Native
byte helper fixture checks exact control/high bytes and plain
run work, actual write failure sticky on borrowed read-only
file, real output/archive, emitted bytes/calls and process
mmap/munmap. Full real production editor serializer/caller
route validated separately by maintenance candidate, not
claimed complete Native body/self-host.

First actual direct compile refused rc1, outer1.428086223 s,
fixture main.cpp:10:114 member access on incomplete class.
Current selected CP26 byte_output deliberately includes only
the opaque output API, not OutputStream layout. Fixture
standard stdout now uses the same actual counted free
write/flush functions as production; explicit genuine
native_output.hpp included only because the fixture itself
owns a borrowed read-only OutputStream and inspects status.
The production serializer keeps the opaque API, no class
admission or runtime change. First raw editor-json-bytes-native
retained, no link/target; rerun only corrected direct gate.

Corrected actual current CP26 selected Native direct gate
PASS3/3 3.477149199 s, raw editor-json-bytes-native-opaque.
Compile1.452344216 s, 36696-byte ELF and 29 actual source
input identities; actual internal link1.784847554 s,
13 objects/614 relocations/41120-byte executable, output1,
EH1. Actual target42 .070702694 s, exact quote/control/raw-high
bytes and sticky read-only failure, 96 total stdout bytes
in 21 actual write calls. Actual plain counted run 3 calls/
7 bytes, deliberately failed emitter stopped after 2 calls.
Six actual mapping extents (56,56,72,104,104,71 bytes)
and six matched releases, no outstanding extent; actual
read-only fd closed and zero write attempts. This is actual
quote and borrowed output primitive, not yet entire Native
editor facts serializer body. Current full production
maintenance route joint gate pending. No first failed
fixture or prior CX HEX/route repetition.
