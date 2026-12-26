# S40 actual Native selected stream forward declarations (draft)

Original CX root main with the actual installed initializer/platform
runtime passed the earlier missing initializer_list dependency. Its
next actual preprocessor failure is nlohmann/json.hpp:26:6 missing
<iosfwd>, compile958.310455 ms / outer1.143528764 s, no object.
Original CXC separately stops at <ostream> in
dev/cxc_interpret_input_plan.h:6:2; its actual output writer migration
is distinct, not proof of a standard stream object.

Actual open-source owned sdk/runtime/include/cx/iosfwd.hpp already
has the stream template and alias catalog, but the old generic path
includes bits/char_traits.h and bits/postypes.h, and the legacy
wrapper uses include_next in hosted mode. The Native selected
declaration-only header now shares that same owned catalog,
extracted to cx/iosfwd_declarations.hpp; old generic path retains the
actual bits-dependent __ostream_insert declaration only in its old
scope. Native selected <iosfwd> includes the exact common forward
declarations, without host bits, stream completion, streamsize
guess, char state/fpos/streampos definitions or alternate toolchain.
char_traits/allocator/basic_string forward declarations introduce no
duplicate default template arguments for the actual selected owning
char string implementation. The catalog contains the already owned
stream primary declarations and aliases, not stream bodies.

Official [iosfwd.syn] https://eel.is/c++draft/iosfwd.syn explains the
forward-declaration and shared-default requirement. Actual vendor
nlohmann implementation later needs more than declarations:
:6555--6599 real istream/rdbuf/sbumpc/sgetn/rdstate/clear;
:15692--15708 stream put/write; :24017 formatting width/fill;
actual <istream>, <ios>, <ostream> later. The upstream selected
char_traits currently has no stream position/state type and these
body operations remain unsupported; do not disable JSON I/O or
fabricate complete stream definitions to pass preprocessing.

Actual focused source header gate compiles two ordinary Native TUs,
one declares stream types before actual selected string, the other
after. It checks real aliases/type identity, opaque pointer/reference
functions and actual selected owning character storage, links/executes
only the null pointer identity and real string paths, no fabricated
stream objects. Incomplete object/member access must fail semantic
analysis, and unproved pointer use must refuse Strict, no object.
Actual source header direct witness first and selected installed same
gate after component update. No compiler rebuild unless actual gap.
Full stream/parser/own-source bootstrap remains unproved.

Direct actual source declaration gate first PASS7/7 in3.168932774 s,
using the existing signed-platform-list combined runtime's pinned
real selected string. Before-order compile824.905381 ms, physical
14120-byte object, dependency facts accepted complete 18 input
identities/64695 bytes/65 probes, typed2483 walk nodes/248 actual
direct calls. After-order compile685.924996 ms, physical14200-byte
object, accepted complete18 identities/64935 bytes/65 probes,
typed2493 walk nodes/251 direct calls. Both real dependency records
show actual shared source declaration file and the physically
installed selected string header, no shadowing string. Internal
link545.340493 ms: seven objects,154 relocations, seven archives
(19 decoded/4 selected), two runtime members built (1 EH,0 RTTI),
12288-byte validated ELF; actual target42 in19.488268 ms. Actual
owning string operations and opaque null pointer identity execute;
no stream object exists or stream method is invoked.

Actual incomplete_object.cpp:7:25 rc1 "variable of incomplete type"
(181.913471 ms), incomplete_member.cpp:7:35 rc1 "member access on
an incomplete class" (175.922344 ms), no objects. Real Strict
strict_pointer.cpp rc1 in398.207686 ms, 64 CXN0001, two functions
checked, zero physical/ABI/LowIR/machine proof. Actual source
:7:1 pointer parameter outside native scalar scope; :7:52/:7:60
unproved direct scalar operand, plus actual declaration template
boundaries. This is actual fail-closed incomplete/opaque type scope,
not fabricated stream support. Raw
/evidence/S40/receipts/iosfwd-source. Installed wrapper/header proof
and original root source retry pending coordinated component update.

Final installed actual same-source gate first PASS7/7 in8.790013110 s
(current environment observed slower), current actual combined driver
39478600 bytes and freestanding-headers exact11/19540 bytes. Before
1738.888605 ms/object14120 bytes, after2148.283145 ms/object14200
bytes; both accepted complete19 input identities/72 probes,
respectively64908/65148 input bytes. Both actual dependencies identify
the physically selected iosfwd wrapper, shared declaration header and
actual selected owning string (not project source). Same actual typed
248/251 selected direct calls. Internal link1805.633708 ms:
seven objects,154 relocations, seven archives/19 decoded/4 selected,
two runtime members built including one EH and zero RTTI,
12288-byte validated executable. Target42 in70.110910 ms, same
no-stream-instance actual owning string and opaque pointer identity
behavior. Actual incomplete object/member: same source points7:25
and7:35, rc1/no object (536.882362/546.006929 ms).
Strict pointer rc1 in1053.162324 ms, same64 CXN0001/two checked
functions/no object, ABI, LowIR or machine proof, same exact
strict_pointer.cpp:7:1/52/60 and now selected declaration source.
Raw /evidence/S40/receipts/iosfwd-installed.
Actual stream/state/position/body operations remain unsupported; no
complete standard stream or full parser/self-bootstrap claim.
