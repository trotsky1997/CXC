# S40 selected Native finite functional component (draft)

Actual root src/main.cpp includes cps_model_cli.hpp -> cps.hpp ->
cx.hpp -> third_party/include/nlohmann/json.hpp:23:2, where the prior
Native selected SDK reports missing <functional>. The vendor's real
required operations include typed/transparent less/equal_to, class
template specializations, bool/i64/u64/u8/binary64/string hashes, and
owning function<bool(int,parse_event_t,BasicJsonType&)> with a uint8
event enum. Actual CPS source src/cps_load.cpp:32--53 explicitly
throws ParseLimit from the callback and catches outside parse;
other real callbacks update live duplicate-key containers. The
actual vendor receives a callback value (possibly copied from a live
lvalue), moves it into its parser, copies the const owner into the SAX
parser and checks nullable state before const invocation. No generic
assignment, swap, target introspection, arbitrary callback signature
or mutable/throwing-copy/large targets were needed by this observed
path. The previously implemented actual finite callback's ordinary
throwing-owner gate passed 8/8, including real typed exception unwind.

Selected functional exposes the real class template comparators
backed by existing verified typed/transparent forwarding primitives,
deliberately refusing pointer order. Hash primary is only declared;
actual finite specializations delegate the scalar and binary64 hashes
(including equal signed zero) and byte-counted selected string hash,
including embedded NUL/high bytes. Both comparator and hash remain
real class templates, so downstream actual specializations are
possible. This is an explicit selected subset, not the entire
standard library, no include_next or generic hash fallback.

Only the actual parser callback signature of std::function is
defined; all other signatures remain incomplete. It owns the same
actual 64-byte/16-aligned finite inline callback, whose exact typed
event, const-callable result, nonthrowing construction/copy/move/
destructor constraints still apply. Lvalue construction performs one
actual direct owned copy, rvalue transfers once, empty/null and const
copy/move reflect real owner state. Invocation propagates target
exceptions; empty invocation throws a genuine std::bad_function_call,
not a trap. The actual existing std::exception out-of-line ABI
declaration is shared with sdk/runtime/exception_base.cpp. Its
selected branch defines only that existing base and the actual
bad_function_call leaf, with real virtual destructor and what; the
older generic build defines its previous other leaves. Runtime
provider is compiled from actual source and physically validated,
not generated synthetic exception or duplicate arbitrary base runtime.
Internal linker RTTI fallback was observed to supply only unresolved
base typeinfo, not a complete base vtable/what. Actual archive/ELF
closure and virtual exact/base catch must be verified before admission.

Actual focused consumer uses the selected physical <functional>
and <string>, typed and transparent real string comparisons,
all exact supported hash forms and class-template specialization,
real nullable/lvalue/copy/move/const invocation, typed parser-limit
exception and recovery, catch by exact bad_function_call and base
std::exception with virtual what, and a real reference-capturing
lambda passed through the actual conversion/copy path. Individual
unsupported signature, enum, capacity, throwing copy, pointer order
and hash controls must refuse; same-source Strict refuses unknown
lifetime/EH proof. No compiler/SDK build before current selected
string candidate is verified and coordinated. Measured actual
component and physical scope pending. No general std::function or
full nlohmann parser/self-bootstrap claim.

Pre-package first actual source probe PASS 4/4, 2.270481515 s, exact
previous verified selected-string SDK. Existing actual exception_base.cpp
selected branch compile 351.990268 ms: complete dependencies 2 identities,
2464 bytes, 1 probe; ELF64 x86-64 relocatable exception_base.obj 5088 bytes.
Actual physical 19 section headers/22 symbols, 10 strong definitions
(eight D0/D1/D2/what functions, two vtables) for std::exception and
std::bad_function_call, exactly four weak RTTI/name definitions:
_ZTSSt9exception (13 bytes), _ZTISt9exception (16),
_ZTSSt17bad_function_call (22), _ZTISt17bad_function_call (24).
Actual four COMDAT groups are exactly those signatures: names each
one rodata section; actual type-info groups each one rodata and its
associated relocation section. Actual five undefined globals:
__cppgm_eh_top, cppgm_builtin_operator_delete, __cppgm_eh_dispatch,
_ZTVN10__cxxabiv117__class_type_infoE and
_ZTVN10__cxxabiv120__si_class_type_infoE. Actual 67 relocations:
54 text PC32/PLT32 and 13 read-only absolute64; no additional TLS
or writable material. This bounded known member is the precise
physical validator scope, not a general COMDAT or weak relaxation.

Source fixture compile 1218.290536 ms: 64544-byte ordinary Native
object, actual accepted complete 26 input identities / 90552 bytes /
79 probes, including the original functional production header and
actual pinned selected string header/implementation; typed 3914
nodes, 283 direct calls, 14 template instances. Actual internal link
404.495156 ms: 8 objects, 865 relocations, 5 archives / 17 decoded /
4 selected, 7 runtime members built including 2 EH and 1 RTTI,
28672-byte validated image. Actual target returned 42 in 15.526929 ms:
including real lvalue copy/move, reference-capturing callback,
two genuine empty-call catches by exact/base ABI with virtual what,
typed parser-limit propagation and all supported comparator/hash checks.
No external frontend or linker fallback. Raw physical ELF and actual
process observations: /evidence/S40/receipts/functional-source-probe.
Selected functional package/closed archive validation and actual
installed negative gate remain pending the coordinated candidate.

Actual initial selected installer refused the functional archive with
"unexpected exception literal extent". The exact decoder symbol-name
accessor returns const char*, and the narrow validator was comparing
pointer identity rather than text both for these literal names and RTTI
group identities. Corrected only to std::string_view content comparison,
preserving every actual expected name/byte/extent and bounded group/
relocation/import constraint. The original real failed install remains
retained; no blanket COMDAT or weak symbol admission.

Final installed actual component first semantic suite PASS 10/10 in
7.985098143 s; current real combined runtime installed driver 39395960
bytes, selected functional 9 physical headers / 22195 bytes, real
one-member archive 5610 bytes with actual exception.obj 5088 bytes.
Direct ordinary Native compile 1081.175458 ms, 64544-byte object,
27 pinned input identities / 91345 bytes / 94 probes. Typed facts
3943 walk nodes, 286 direct calls, 14 actual template instances.
Internal link 594.257282 ms, 8 objects, 866 relocations,
6 actual archives / 18 decoded / 5 selected, exactly one functional
member decoded and selected from libcxrt-functional.a; 7 runtime
members built (2 EH, 1 RTTI), 28672-byte validated ELF image. Target
returned 42 in 19.392599 ms: actual supported comparison/hash,
callback ownership, typed thrown limit, exact/base exception catch
and virtual what, live reference-capturing lambda. Actual physical
installed header dependency verified by the real producer, no
alternate frontend or linker.

Six real semantic refusals (rc1/no object): unsupported signature
source:3:36 incomplete type; wrong enum installed callback:22:5;
oversized target installed inline slot:27:5; throwing copy installed
callback:67:9; pointer total order installed functional:24:9 (actual
static assertions); unsupported float hash source:3:19 incomplete
class object. Same-source Strict rc1, first actual CXN0001 at
type_traits_core.hpp:8:19 (unproved template parameter), with no
accepted object. All final raw observations:
 /evidence/S40/receipts/freestanding-selected-functional.
This is a bounded functional component, not the full <functional>
standard interface, nlohmann parser proof or a bootstrap generation.
