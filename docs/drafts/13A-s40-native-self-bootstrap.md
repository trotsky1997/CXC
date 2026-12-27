# S40 actual Native Strict CXC self-bootstrap

The selected product is the complete Native CPU CXC driver defined by
dev/Makefile, not an auxiliary interpreter, Cpp2 fixture, individual
kernel or host-compiled maintenance binary. The authoritative configured
CXC_NATIVE_SOURCE_IDS expansion supplies every engine source; the real
cxc.cpp and cppgm.cpp (-Dmain=cxc_native_main) entries supply the same
driver closure. No hosted GCC pass/link input, external compiler,
replacement implementation, seed object or existing binary is admitted.

The new sdk/native_self_bootstrap.py is an actual fail-closed generation
runner. It expands the formal Make source set, checks each physical
source identity, allocates a fresh output tree, invokes the exact selected
Native Strict CXC for each required source in order, requires actual
accepted per-object safety/diagnostic/dependency facts and physical ELF
objects, and only links when every required source is accepted. The
second generation is attempted with the actual newly linked compiler,
not a maintenance seed; the previous real S39 compiler regression then
runs using the actual second generation. The selected installed SDK
headers/runtime are explicit genuine inputs, not claimed as independently
rebuilt by this script. A successful version query or isolated native
compile does not prove self-bootstrap.

The actual Native Make inventory has 707 unique engine IDs plus the two
entry sources (709 required TUs). Existing historical sdk/bootstrap.py
requires engine==gcc and hosted GNU components; PA35's historical ladder
uses host configuration/toolchain components. Neither qualifies here.

Initial actual source admission must be tested, not inferred. The
cxc.cpp entry includes cxc_platform.h, which requires cerrno, cstdio,
cstdlib, cstring, iostream, string, vector and POSIX definitions. The
installed current minimal Native SDK supplies eight headers only. The
actual compiler implementation additionally uses dynamic standard
library containers, ownership/heap and exceptions, complex typed C++
and cross-TU calls. The real driver/host_environment.cpp obtains a
generated cppgm_builtin_host_config.h from the historical compiler probe;
the current native SDK does not provide a safe genuine replacement.
No placeholder header or host environment is silently admitted.
These are pre-run constraints, not claimed actual compile diagnostics.

The attempt records raw argv/stdout/stderr, observed per-action elapsed
time and physical proof, actual accepted and not-attempted counts,
link and product tests only when genuinely executed. An actual blocked
source retains failure evidence and leaves later actions and generations
not attempted. A blocked receipt is not a completed S40.

Actual first-candidate observations pending the shared authorized run.

## Actual first-candidate result (blocked)

Actual inventory/admission unit rc0 in 0.148564751 s. Complete
selected Native source inventory: 709 physical required TUs
(13,837,831 source bytes); Make expansion 184.359039 ms. Actual
Native CXCfronted version query rc0 50.989411 ms. Real first
compile dev/cxc.cpp rc1 in 537.503240 ms; precise structured
preprocess diagnostic at actual dev/cxc_platform.h:3:2,
"include file not found", original include <cerrno>, complete
one diagnostic, no omitted diagnostics, no safety summary, no
object. G1 attempted1/accepted0/notAttempted708, G2 attempted0/
accepted0/notAttempted709. No actual link, generation binary or
product test. Actual full-gate wall time 2.246976837 s (rc1);
the canonical project gate also refused before Native compilation.
This is an actual blocker, not S40 success.

### Selected runtime retry: measured frontier, not bootstrap

The actual explicit combined `freestanding-runtime` installed profile crossed the previous `<cstdio>` failure; the bootstrap runner now permits that explicit component with the corresponding `-ffreestanding` option, retaining the original complete Make-derived 709-source inventory and fail-fast behavior. The same actual full source entry `dev/cxc.cpp`, compiled Native Strict by the installed candidate using its real sysroot, stopped at `dev/cxc_platform.h:9:2`, the written `<cstdlib>` include. The actual complete preprocessing diagnostic has one error, none omitted, and no object. Compile elapsed 1.372850352 s; whole traced attempt elapsed 3.170800265 s, exit 1. Generation 1 attempted 1, accepted 0, deferred 708; no link and no Generation 2. The earlier `<cerrno>` and `<cstdio>` failures remain actual baseline receipts, and this selected retry is a measured dependency-frontier advance only, not a Native Strict self-bootstrap acceptance.

### Selected cstdlib/runtime frontier

The next actual selected combined runtime installed scoped cstdlib in addition to the preceding errno, stdio and header components. The original first required translation unit `dev/cxc.cpp` was attempted using the new actual Native Strict driver and explicit `freestanding-runtime` scope; the complete real Make-derived inventory was still 709 sources. Preprocessing crossed the previous `<cstdlib>` dependency and the subsequent `<cstring>` line, but refused the real written `<iostream>` include at `dev/cxc_platform.h:11:2` (complete one diagnostic, zero omitted). Actual compile returned 1 in 1.926682021 s, whole traced run returned 1 in 3.708631351 s. There was no object, accepted source, link or derived compiler: generation one attempted 1 and deferred 708; generation two did not run. This is only a measured dependency-frontier advance, not a full Native Strict bootstrap.

### Explicit selected output frontier

The next actual selected combined runtime included the explicit Native output member, and the real Linux freestanding `dev/cxc_platform.h` route uses its installed `<cx/native_output.hpp>` rather than the hosted `<iostream>` include. The unchanged actual full-source inventory was 709. Its first required translation unit `dev/cxc.cpp` now passed the former iostream preprocessing boundary and rejected the real next written `<string>` include at `dev/cxc_platform.h:16:2` (complete one diagnostic, zero omitted). Actual compilation returned 1 in 2.052284104 s, the complete traced attempt returned 1 in 3.891015539 s. Exactly one source was attempted, zero accepted and 708 deferred; there was no object, link, or second generation. This is a measured dependency-frontier advance only.

### Selected char string frontier

The newly installed combined freestanding-runtime exposes the scoped physical six-header char-string component. Its actual selected consumption gates passed. The real first required CXC translation unit `dev/cxc.cpp` was attempted again with the actual new Native Strict compiler and its selected combined sysroot. The actual Make inventory remained 709 sources; preprocessing crossed the previous `<string>` include and rejected the next real written `<vector>` at `dev/cxc_platform.h:17:2`, with one complete diagnostic, zero omitted. Actual compile returned 1 in 2.865293090 seconds; whole traced attempt returned 1 in 4.572654659 seconds. One source attempted, zero accepted, 708 deferred, no object/link/second generation. This is a measured dependency frontier, not full bootstrap acceptance.

### Selected finite vector frontier

The actual selected combined runtime now includes the verified finite vector and functional components, and actual vector and functional consumption returned 42. The original first required CXC source `dev/cxc.cpp` again used the actual new Native Strict compiler with the selected combined sysroot and full Make-derived 709-source inventory. Real preprocessing passed the previous `<vector>` line and refused the written `<fcntl.h>` at `dev/cxc_platform.h:29:2`, one complete diagnostic with zero omitted. Actual compile returned 1 in 3.261073195 s; whole traced run returned 1 in 5.036217674 s. Exactly one source attempted, zero accepted, 708 deferred, no object/link/second generation. This frontier is only measured partial progress, not a Native Strict bootstrap.

### Selected platform frontier

The actual combined runtime now includes the selected Linux platform provider and verified initializer-list support. Real installed consumers returned 42. The original first required CXC translation unit `dev/cxc.cpp` was attempted using the new actual Native Strict compiler and selected combined sysroot with the complete 709-source Make-derived inventory. Real preprocessing passed the former raw platform `<fcntl.h>` boundary after the scoped production migration, advanced into `dev/cxc_interpret_input_plan.h`, and refused its written `<ostream>` include at 6:2, one complete diagnostic and zero omitted. Actual compile returned 1 in 4.540965443 s; whole traced attempt returned 1 in 6.375418941 s. One source attempted, zero accepted, 708 deferred, no object/link/second generation. This is only a measured dependency-frontier advance, not full Bootstrap acceptance.

### Interpretation output and range frontier

The new actual Native compiler uses the verified scoped interpretation output helpers and checked input-range arithmetic in real production sources. The selected combined SDK includes the physical declaration-only iosfwd headers. The original first required CXC translation unit `dev/cxc.cpp` was attempted with that actual Native Strict producer and selected sysroot, preserving the complete 709-source Make inventory. Real preprocessing crossed the former written `<ostream>` boundary in the interpretation input plan after the scoped output migration, advanced into `dev/cxc_interpret.h`, and rejected the written `<sys/wait.h>` include at 8:2. The one complete diagnostic has zero omitted. Actual compile returned 1 in 14.816530798 s; whole traced attempt returned 1 in 19.824386842 s (actual host slowdown retained). One source attempted, zero accepted, 708 deferred, no object, link or second generation. This is measured partial frontier progress only.
### Scoped process and memory frontier

The actual new Native producer includes the narrow immutable wait-status
proof and selected process/memory closure. All actual installed process,
allocation, allocator, unique ownership and selected archive control
gates passed, including the affected real pinned-system provider
regression and independent wait-status audit. The initial selected
installer refusal on the physical allocation provider's unavailable
private `<cstdlib>` include was retained; the same compiler accepted
the source-only correction against its existing owned runtime header.

The original required CXC translation unit `dev/cxc.cpp` was attempted
using this actual 39,310,000-byte producer and matching combined
freestanding sysroot, preserving the full real Make inventory of
709 sources / 14,030,849 bytes. Real preprocessing crossed the previous
`<sys/wait.h>` line after the scoped actual process migration; the next
written include refused is `<limits>` at `dev/cxc.cpp:14:2`. The actual
compile returned 1 in 16.443132428 s; the entire traced attempt returned
1 in 21.482178864 s. Exactly one source attempted, zero accepted,
708 not attempted, zero object bytes, no native link or second
generation (0 attempted, 0 accepted, 709 not attempted). One complete
actual preprocess diagnostic, zero omitted; no safety acceptance or
dependency success was recorded. This is a measured dependency-frontier
advance only; neither repository has completed its own-source Native
Strict bootstrap.

### Selected limits and array frontier

The actual next maintenance producer includes the selected finite limits
and fixed array headers, and the real device-counter production helper
extraction; matching installed limits/array and independent actual
device-counter gates returned 42. The original required real
`dev/cxc.cpp` was attempted with that new actual Native Strict producer
and matching combined freestanding sysroot, preserving the real complete
Make inventory of 709 source paths / 14,030,361 bytes. It crossed the
previous `<limits>` preprocessing boundary and reached an actual
semantic rejection in the installed finite vector implementation:
`cx/native_vector.hpp:311:5..17`, static assertion failed for the
explicit `supported<T>` predicate, reached via installed vector and the
actual source inclusion `dev/cxc_platform.h:17` from `dev/cxc.cpp:3`.
The exact unsupported production instantiation must be identified and
implemented without broadening the finite trait permissively. Actual
compile returned 1 in 8.179041091 s; the whole traced attempt 1 in
10.317901399 s. One complete diagnostic, zero omitted, zero object
bytes, one attempted / zero accepted / 708 not attempted in G1;
no link, no G2 attempted / accepted (709 not attempted). This is a
different actual semantic dependency frontier, not full bootstrap.

### Selected G1 dependency closure frontier

The actual next maintenance producer and matching SDK passed the
selected stdexcept archive, installed generalized-vector, forward-list,
expected, and actual object writer production assembly gates. The
original required `dev/cxc.cpp` was then attempted once with the actual
39,409,632-byte new Native Strict producer and matching combined
sysroot. Its complete Make inventory is 709 actual paths, 14,038,112
source bytes. The previous finite-vector unsupported-element assertion
is crossed. The new complete actual semantic diagnostic is no member
of that name, `dev/cxc_interpret_input_plan.h:37:38..49`, the actual
existing `std::string::find_last_of("/\\")` call. Actual compile
6.400648216 s returned1, whole traced attempt8.261520143 s. No
object, 1 attempted / 0 accepted / 708 not attempted G1, no link
and no G2. This is a measured new semantic dependency frontier,
not a product or generation acceptance.

### Selected span, map and bounded math/string frontier

The actual next 39,401,136-byte maintenance producer and matching
combined runtime admitted the selected installed span, ordered map,
bounded math and actual string reverse-search prerequisites; the
affected real AssemblyWriter file action also preserved the exact
previous physical 1032-byte listing. Original required
`dev/cxc.cpp` was attempted once using this actual Native Strict
producer and matching selected sysroot, preserving the actual 709-source
Make inventory (14,039,017 bytes). It crossed the previous actual
`find_last_of` member absence and next refused the actual written
`std::to_string(n)` path expression in
`dev/cxc_interpret_input_plan.h:98:26..28` (undeclared name at std
token). Actual compile8.127624996 s rc1, whole traced attempt
10.055424313 s. One complete semantic diagnostic, zero omitted,
zero object bytes; 1 attempted /0 accepted /708 deferred G1,
no link or G2. A concrete new owned decimal formatting prerequisite,
not a completed source or generation.

### CP17 actual matching producer and original entry

The prior Cloud executor became inaccessible after 121 real maintenance
CXX starts, with no final binary or acceptance. An isolated dedicated
WSLc GCC16.2.1 task-only maintenance build used the frozen exact 68
paths and full configured source, not mixed GCC14 objects. Actual 709
CXX +1 link, 222.010965209 s, 35360920-byte producer. First selected
install0.399791113 s. Four positive selected gates then refused
the actual relocated relative char_traits_core dependency, corrected
only to its canonical explicit cx include. Same producer installed
again0.382343890 s and the four previously blocked positives passed
(three ordinary compile/link/target gates and tuple four actions).
Arena installed four actions had already passed, not repeated.
The actual first Strict enum proof rejected ABI signature, so the
necessary isolated correction used same configured object root but
actually rebuilt709 dependent CXX +1 link in 232.252250256 s; new
35403544-byte candidate, selected install0.368599839 s, true corrected
enum CLI compile/internal link/run42 and seven scope refusals passed.
Separate actual LowIR 8/8 already passed; no repeat. Neither maintenance
producer is a Native own-source generation.

The actual full failfast G1 original attempt on the corrected canonical
header candidate preserves 709 inventory entries/14052498 source
bytes, actual first original entry/cxc at dev/cxc.cpp compile
7.639601666 s (outer traced9.497210565 s), rc1, no object. Crossed
previous std::to_string, next written
sdk/runtime/include/cx/base64_bytes_core.hpp:8:1 real function
redefinition included by dev/cxc.cpp:6. One attempted/zero accepted,
708 deferred, no G1 link or G2. Exact first failure preserved.
No duplicate outer entry on ABI-only correction; the necessary
distinct sema source was probed separately with the actual refreshed
installer receipt and exact original inventory/flags.

### CP18 actual scoped prerequisite and original entry

The true missing-cmp stamp churn was corrected only in the existing
three configuration stamp publication recipes. Exact focused 8
observations (5 helper and 3 actual Make calls) passed; same bytes
preserved all inode and mtime, one deliberate compile flag change
affected only its stamp, zero compiler objects/link. The subsequent
necessary CP18 exact 58 changed source paths used same GCC16
configured cache and preserved all three actual stamp identities.
295 actual affected CXX +1 link, 111.948199161 s, 34714096-byte
producer. Actual matching 32/18/6 selected install1.441989297 s,
35188604 bytes total; five installed positive gates all PASS
(string-fwd4, base643, optional3, unordered3, concepts3), bounded
max3 parallel span6.668485374 s. No unrelated direct gate repeated.

Original CXC failfast actual entry/cxc crossed previous physical
base64 function identity conflict. Exact 709 inventory rows /
14054815 source bytes, first actual compile7.298551026 s, whole
traced attempt9.215540552 s, rc1 precisely dev/cxc.cpp:541:24..26
undeclared std in actual std::any_of predicate expression on the
driver's request.rest sysroot flags. No object/link/G2,
1 attempted/0 accepted/708 deferred. No current G1/G2 acceptance
or whole-product Native generation.

### CP19 measured bounded prerequisites and real original entry

Exact CP19 joined 58 differing source/test/draft paths on the
same configured GCC16 maintenance cache, 45 actual affected CXX
and one link, 35.279264446 s, new 34739656-byte producer. All
three actual configuration stamp identities remained unchanged,
664 of 709 configured TUs were not recompiled. Exact selected
35/20/6 closure installed first0.594046384 s, 35234325 bytes,
real platform6160B provider/archive6642B. Seven matching gates
passed first (Strict alias12, any_of3, valarray3, compare3,
suffix positive, actual output transaction and isolated validator
controls). Max3 wave6.013396408 s. Archive negatives are real
exact refusal/default isolation/restore; original selected archive
unchanged. Earlier direct results preserved, not repeated.

Actual original CXC entry crossed any_of, next real written
R_OK in dev/cxc.cpp542:57..60, undeclared name at the access
predicate for the hosted/sysroot route. Actual compile7.914044772
s, outer traced9.869107109 s, 709 actual required inventory rows /
14064484 source bytes, 1 attempted/0 accepted/708 deferred no
object/link/G2. No Native own-source generation.

### CP20 actual scoped maintenance and original entry

Current 38 differing CXC paths were applied to the same configured
GCC16 maintenance cache. Actual232 affected CXX +1 link,
88.584593823 s, new 34742240-byte producer; all three config stamp
identities unchanged,477 of 709 configured actions not repeated.
The exact 35/20/6 selected package added one genuine <exception>
wrapper (functional10/23366 B, existing 5610 B archive unchanged).
Actual selected install first0.663414615 s,35237310 B total.
Actual installed exception positive-only4/4 first3.094671635 s;
all earlier seven scoped direct gates preserved, no duplicates.

Current original CXC entry crossed R_OK/linked GNU capability
boundary, next dev/cxc.cpp667:34..36 undeclared std in actual
std::strchr on its quoted diagnostic hex validation. Actual original
compile7.712174477 s / outer9.765628341 s, 709 inventory rows/
14063131 source bytes, 1 attempted/0 accepted/708 deferred without
object/link/G2. No Native own-source generation.

## CP21 measured maintenance and actual frontier
Initial interrupted mixed source overlay: 107 CXX starts, no link, rc-2 in
41.484529312 s, no new producer. Resumed 509 CXX + link in170.935391648 s
produced a mixed-cache candidate34742848 B; actual first record gate exposed
stale native_strict_scope.o ABI counters. Read-only dependency closure identified
107 stale objects among614 actual affected; 507 already rebuilt correctly.
Exact invalidation of only those107 object mtimes, preserving bytes and source,
then actual107 CXX + link68.300380090 s, no extra/missing objects, three configuration
stamps unchanged; coherent maintenance producer34747024 B and selected install
0.595915524 s. New physical scope symbols and matching Strict declaration gate
13/13 in1.607952392 s. No semantic waiver. Prior mixed candidate actual outer
source entry crossed strchr to std::cout undeclared at cxc.cpp667:2 in
7.812361089 s (709 inventory/14066848 B, 0 object or link). This dependency
frontier is not an accepted coherent product action. Fresh coherent sema only
remains blocked target_model.h82:1, no full bootstrap generations.

## CP22 coherent maintenance and original source
All44 exact joint source/test/draft byte differences were written at current
mtime, never preserving stale source timestamps. Single actual configured
maintenance618 CXX+link211.602775490 s, producer34782160 B, unchanged all3 stamps.
Matching selected runtime installation0.605896732 s, exact affected production
CLI6/6 in0.552105916 s, real provider/inspect/ordinary importer/internal link/target42
BMI5/5 in0.984369999 s (3752/1208 B objects, BMI692 B, executable4096 B),
selected numeric positive3/3 in3.064611207 s. Actual original outer CXC
entry crossed std::cout to cxc.cpp836:4 std::replace undeclared; actual8.654177613 s,
709 inventory/14073348 B, one source attempted, no object/link/test/G2. The
maintenance artifact is not a Native self-host generation.

## CP23 exact coherent maintenance and actual first Strict frontier
All33 actual joint CXC files copied differing bytes at current write timestamps,
unfinished thread/EH/TLS source explicitly excluded. One same-config actual -j3
maintenance230 CXX+link108.624372949 s, 34781032 B producer, all3 stamps unchanged.
One matching selected install0.547239182 s. Original whole inventory required
entry/cxc crossed earlier undeclared replace to true Strict CXN0001, first
native_descriptor_linux.hpp11/12 global objects then actual stdio aliases;
64 complete diagnostics (type_traits_core33, allocator7 etc), 11.737062639 s
actual/13.777550588 s outer, inventory709/14074231 B, one actual source attempted,
0 object/link/test/Native generation. No source or Strict proof waiver.

## CP24 exact isolated first thread-state and selected archive gate
Actual first coherent maintenance46 CXX+link40.176149405 s, all3 stamps unchanged,
producer34799232 B. Full selected runtime first rejected functional unexpected
text relocation. Actual matching stdio-only0.265407143 s and default core
thread-state19/19 actual single-thread layout, host encoder unit passed
(4.196429310 s CLI), no worker execution. Actual identical installer flags on
three affected providers measured functional5168 B/30, allocation10832 B/66,
stdexcept32328 B/294 true zero-addend TPOFF32 __cppgm_eh_top UND GLOBAL STT_TLS.
Exact validator-only1 CXX+link6.964071353 s then full selected retry rejected
memory text group with actual string-literal pointer comparison warning. Correct
only lexical name std::string_view, one affected CXX+link4.451299009 s, final
34803648 B producer, all3 stamps unchanged. Full selected accepted0.376255938 s
(35303095 B), EH archive controls6/6 and clock installed+3 archive controls
passed. Original CXC actual10.371942933 s (709 inventory14086691 B), first
selected stdio type alias instead of descriptor globals, 64 complete findings,
zero accepted object/link/test/G2. No whole Native generation and no worker
concurrency claim.

## CP25 coherent selected decimal/UTC and narrow opaque/allocator gates
All35 exact CXC byte-differing paths wrote fresh current timestamps; actual
same-config14 CXX+link20.807796676 s, producer34879400 B, all3 stamps unchanged.
Selected install0.509430788 s, physical cstdlib 3 headers/4 members and platform
11 exact exports. Six matching gates passed: mapped allocator actual9/9
1.247834620 s, opaque Strict10/10 4.526719587 s (six runtime/identity refusals),
UTC actual installed2.415374225 s +3 archive controls, float archive6 controls
actual selected member exact, CX installed decimal bridge3/3. Isolated earlier
CP24 two worker ELF link-only candidates accepted16520 B each, never executed
or merged; no worker concurrency claim. Actual original CXC entry10.629056352 s,
709 sources/14109161 B, first native_output.hpp15:1 class after FILE alias crossed,
64 complete findings, no object/link/test/Native generation.

## CP26 bounded matching build and original source frontier
The coherent maintenance build (GCC16, not a Native generation) executed
18 CXX and one link in21.782349529 s, candidate34892688 B; all three
configuration stamps were unchanged. Actual selected install0.485912047 s,
35409213 B. The new output API has 4 selected headers and one actual5008 B
object in6262 B archive; platform has one3217 B header and one7736 B
object in8386 B archive. RSS and opaque selected output positives plus the
two new exact archive controls passed. Actual original entry inventory
709 sources/14122721 B crossed native_output.hpp class to
char_traits_core.hpp12:1, 11.349604168 s and 64 complete findings (zero
omitted). No accepted original object, link, target, or full Native
generation. Worker provider and concurrent execution remain unmerged and
unproved; independent guard/lease evidence is recorded in its own drafts.

## CP27 actual bounded proof and original source inventory
The coherent maintenance candidate built9 CXX +1 link44.291700635 s
and installed0.799740152 s. The scoped static-member proof initially
refused actual ordinary non-template direct member demands (not an
instantiation flag). Exact source correction, one CXX+1 link12.034206129 s,
produced35002072 B, three config stamps unchanged across both builds.
Matching final selected install1.695182707 s/35519001 B, shared38 actual
headers/77960 B. Actual strict/ordinary static-member/traits gate15/15
passed in5.085801275 s including exact negative controls; the independent
production editor route6/6 (stdout/file3875 B byte-identical, three alias
refusals and parse failure preserving prior file) was retained from the
first coherent candidate; no repeated run after unrelated proof correction.
Original actual CXC source inventory709/14136432 B, first original
char_traits_core.hpp13:1 class still refused, 64 complete findings (zero
omitted) in7.785944019 s, outer8.022768918 s. No object/link/target or
accepted Native generation. Isolated worker link/run evidence remains
separate from the canonical product; this checkpoint does not integrate
worker providers.

## CP28 bounded selected worker/catalog and unresolved NTTP physical proof
Coherent maintenance actual7 CXX+1 link19.507429175 s, candidate35073424 B;
first matching selected installed0.597383198 s/35599619 B, shared39 headers
78169 B and actual worker1 header822 B, two actual members7312 B, archive
7920 B. Actual worker archive controls6/6 (four exact refusals, original
unchanged) and fresh production worker selected link3/3 independently
passed. Separately authorized actual target42 executed four workers/two
batches,96 success and12 nested caller-only,3 simultaneous failures,17
matched maps/unmaps8406420 B each total, no residue. This is bounded
actual adapter evidence, not complete original cxrt/Strict selfhost.
Counted tag actual retained compile/physical/link/target/refusal all5
passed; observer-only replay no new compiler action.
NTTP first actual source compile refused four declarations. First exact
declarator identity correction1 CXX+1 link8.258966723 s, still one alias
refusal. Second exact alias correction1 CXX+1 link9.485657869 s,
candidate35077616 B, all config stamps unchanged across each build;
final matching install0.554600462 s/35603811 B. Actual Strict compile
now accepted, but physical nm gate refused three actual weak static
data symbols integral_constant<bool,false>::value,
integral_constant<bool,true>::value and integral_constant<int,4>::value,
plus main. No NTTP link or target; exact zero-runtime-storage proof
unresolved and not checked off. Next dependency work may proceed, but
no original CXC re-probe or Native generation is claimed for this gate.

## CP29 actual bounded constant storage, out_of_range and physical memory
The sole coherent configured maintenance build actual5 CXX+1 link
27.655111126 s, candidate35092000 B, exact28 source/test/doc byte-differing
inputs, all three config stamps unchanged. Full matching selected SDK
actual1.171524439 s/35625443 B, shared39 headers78169 B; stdexcept3 headers
3635 B, actual36712 B object/39768 B archive; platform2 headers3772 B,
2 actual objects8944 B/9686 B archive. All seven matching actual gate
groups pass, including true NTTP zero-storage Strict13 observations,
ordinary retained ODR storage23 observations, exact archive controls6+4,
installed out_of_range, vector::at and real sysinfo physical-memory
positives. Prior direct exception/vector ownership all mapped releases
observed, no legacy EH-arena expectation. No repeated direct negatives
or worker run. Actual original CXC entry remains refused, inventory
709/14153470 B, attempted1 accepted0, actual53.245389034 s
(outer54.916519415 s concurrent wave), first char_traits_core.hpp13:1
class, next type_traits_core.hpp11:1. No accepted original object,
link, target or successful Native generation. Timings reflect actual
shared-resource wave, not isolated benchmark ratios.

## CP30 actual forwarding alias, finite system-error and counted fs paths
Actual initial coherent configured maintenance7 CXX+1 link30.504137398 s
(exact41 changed byte inputs); archive short-name correction was received
after snapshot and required only1 affected validator CXX+1 link5.273823573 s,
4 differing corrections, candidate35209992 B, all three config stamps
unchanged. No known bad name installation attempted.
Actual matching selected install0.691010986 s/35817446 B, shared39
headers78170 B, separate system-error2 headers5922 B/one54440 B
object/58682 B archive; fs-paths1 header1297 B/two objects6936 B/7250 B
archive. Actual bounded alias14 observations, installed counted paths4/4
and finite system-error positive all pass. Both exact new selected
archive controls6/6 and5/5 pass, retaining actual first controls and
resuming only missing actions after observer diagnostic-prefix spelling
correction. Actual original archives unchanged, no full Strict claim.
Original CXC entry actual9.387363050 s (outer9.664702852 s), inventory
709/14165639 B, first char_traits_core.hpp13:1 class still refused;
64 complete diagnostics, zero omitted. No accepted original
object/link/target/generation. Original CX main unchanged missing
<filesystem> not repeated; cgroup source-specific original progressed
to unresolved std::max. Incomplete allocation lifetime proof intentionally
deferred: standalone actual observation refusal and ordinary object
diagnostic retained separately, no untested proof kernel admitted.

## CP31 actual inert void pack, allocation role and selected Linux path owner
The sole coherent maintenance build actual5 CXX+1 link74.411953169 s
(slow host), candidate35214200 B, exact31 paths/29 actual differing
inputs; both existing private shared ownership header source bytes
unchanged, all three config stamps unchanged. First actual selected
install refused new angle role include in private memory provider
.830891112 s. Exact genuine quoted sibling correction had zero
mentions in actual709 configured dependency files, same binary;
matching selected install1.049763962 s/35852524 B, cstdlib4 headers
3144 B with existing4 archive members, fs-paths6 headers31092 B with
existing2 members7250 B archive. Three actual matching gates pass:
void_t14 observations8.510702298 s, allocation-role ordinary3/3
15.772279063 s (3 physical maps/releases, no Strict lifetime claim),
finite Linux path installed13.518733920 s (actual fs paths2/2,
system-error1/1, stdexcept1/1, target42,120 maps/releases). No provider
rebuild or previous direct/host action repeated. Isolated allocation
host units retained separately and not counted as Native proof.
Actual original CXC entry709/14165818 B, actual10.794649512 s
outer11.164235405 s, first char_traits_core.hpp13:1 and next
type_traits_core12:10, 64 complete/zero omitted, no original object/
link/target. Actual original CX main crossed <filesystem> to cx.hpp4:2
<iostream> in2.854530225 s outer3.021165658 s, no object/link/target.
Independent actual backend postdominator original distinct missing
<deque> recorded separately, source work deferred. No full Native
generation. CP32 CX-only dependency evidence separate.

## CP32 actual checkpoint (fixed-record proof remains blocked)

Configured retained-cache first attempt 7 actual CXX starts/0 links
9.563645328 s rc2 (nonexistent U64 LowIR spelling); exact I64 storage
correction 1 CXX+link16.890062870 s, 35236472 B producer. Both
record Strict gates refused typed enum member operation identity; ordinary
focused observation2432 B/134345 B compiler facts. One attempted
source freeze was premature (0 differing, 0 CXX, same-artifact link
6.306649766 s), not a new candidate. Actual marker-confirmed changed
driver correction 1 CXX+link14.399268395 s, 35335536 B producer, all
config stamps unchanged. New selected install .639872657 s/35973860 B.
Actual focused Strict now refused distinct machine enum single-spill
unsigned-byte parameter comparison and LP64 integer-operation proof
in .139305820 s, no object/link/target. CX ordinary layout accepted
initially; initial CX Strict local refused, not retried due common
prerequisite. No broadened proof or complete Native generation.
Actual postdominator ordinary production TU crossed deque, initial
target4 retained; exact direction correction new production only,
retained consumer, link/target42 in5.819624396 s, 580 exact matched
map/releases. This is ordinary Native, not full Strict.
Actual CX original main crossed iostream to set (cx.hpp6:2)
2.573499436 s, no object/link/target. No repeated unchanged CXC entry.

## CP33 actual checked local enum/wide record and selected ordered set

CP32 refusal was preoptimization LowIR integer validation, before
machine/ABI; wide comparisons matched 10/10 while enum2→0 did not.
CP33 exact checked source-owner/slot transfer into integer validator
keeps prior parameter scope and wider proof restrictions. Same configured
maintenance 4 CXX+link19.414789551 s, 35360488 B, 3 stamps unchanged.
Matching selected SDK .744943921 s/36008462 B, actual selected memory
20→22 headers. Focused actual strict record gate13 observations PASS:
enum2/2, wide10/10, integer12/12, actual object2432 B, machine58/292 B,
ABI/object validated, 4096 B target42 and precise refusals. Matching
actual host parameter8 and record11 units both rc0. Actual unchanged
CX real record local fixture3080 B, 12 regions/24 reads/24 field writes,
integer24/24, machine136/655 B, all four validations true, link2obj/
6 reloc/4096 B target42; escape actual CX2004. No old layout rerun.
Actual selected set direct with initial fixture refusal then positive
164 operations/1458 compares/601 matched maps, expected three
refusals (last only resumed). Installed3 action positive accepted.
Original CX main crossed set to sstream, 2.804576414 s. Original
cxrt now first type_traits_core.hpp12:10 template basic substitution,
3.457406399 s, no object/link/target. No full product acceptance.

## CP34 actual selected allocation transaction and independent CFG

Provisional bounded lexical allocation resource proof now passes real
selected CXC compile/link/target42 and controls (21 actual actions).
Earlier real refusals preserved: private spill typed access, null
constant, physical .o Host vs .obj Course and serialized reserved
metadata. Exact supported LowIR typed store/load and Copy ptr zero,
actual selected roles, precise four final physical call sites and
reserved metadata roundtrip, object2888 B/image4096 B, 5 objects/
27 relocations, actual 72 B map/release. No blanket allocator proof.
Initial coherent 37 path maintenance attempt114 CXX starts/no link
98.588731552 s failed incomplete SemanticGraph; exact include
resume5 CXX+link6.319391969 s. Three subsequent causal exact
corrections1 CXX+link7.734000990 s,1+link7.954010688 s,
1+link18.541412403 s, then reserved reader2+link16.704695519 s,
actual final35482528 B compiler and matching SDK36130502 B/.643325965 s.
Config stamps remained unchanged. Two affected host units actual
20/23 cases passed, not Native product proofs.
Actual independent control dependence ordinary production source
crossed queue, two failed direct source attempts retained, corrected
4 actions6.796456163 s target42, 555 exact matched mappings/releases,
9 real graph cases. Not part of this allocation maintenance producer:
separate actual ordinary source evidence on CP33 selected SDK.
Actual original lowir_cfg.cpp distinct CPU Strict compile-only row
5272 B refused missing vector member emplace_back line32:11 in
2.833060561 s, no object/link/target/GPU.
Actual coherent current CX maintenance 101 differing inputs of3521
compared, first63 CXX progress/PCH1/2 links and actual regen1
88.403778742 s failed catalog private name ambiguity, exact rename
resume458 CXX+3links455.228741450 s/PCH0, actual schema embed
1 CXX+link23.233648922 s/PCH0/regen1. Final56820504 B CX.
Fresh actual selected CX transaction first refused unknown schema
field; corrected canonical schema actual target42 and six refusals
PASS, 7 actual actions, 4.194331236 s child total, exact prior bytes
preserved, actual 72 B measured map/release. No full Native generation.

## CP35 actual selected bool selectors and original CFG

Actual ordinary bool selectors five observations PASS; actual CFG
production and existing fixture plus consumer six actions target42,
79992/114384/76760 B objects, 12 object/2631 relocation/69744 B
image, 60 matched maps/releases5861 B. Actual previously proven CP34
control-dependence two production files now integrated into configured
producer without repeating prior gate. Exact coherent18 changed paths,
9 CXX+link19.786672783 s, compiler35537056 B, three stamps unchanged;
selected shared39→40 + one genuine header, no archive change.
First actual Strict bool selected compile rc1 .169389380 s with
zero errors and all four proof stages true, rejected final reconciliation
because verified empty primary absent from count. Exact dedicated
accounting fix 3 CXX+link19.995150124 s, same extent changed bytes,
selected install .634282749 s/36185354 B. Actual affected host report
unit pass, compile-link1.733063418 s and target .078407972 s.
Matching actual Strict11 observations PASS, earlier direct ordinary
not repeated. Actual original CX main crossed private fstream
to arguments.hpp4:2 deque after byte-identical verifier move;
source-only boundary plus one actual original refused2.920298377 s.
One actual cxrt original now crosses bool selector into type_traits
is_same template declaration, 4.727068000 s rc1; 64 complete/0 omitted,
typeOnly14/13/7 forward4, empty-primary1, source57, no object/link/target.
No full generation.

## CP36 actual same-type predicate and stable CLI owner

Direct actual same-type ordinary4/4 (nine static assertions and false
refusal). Actual selected shared40→41 + one exact same-type header,
existing selected forward_list changed private friend, count unchanged.
Coherent17 differing paths current timestamps, actual5 CXX+link
17.473467427 s, 35578648 B, three stamps unchanged. Actual matching
SDK .652024730 s/36227567 B, installed forward_list20526 B exactly
same source bytes. Actual matching Strict same-type12 observations
PASS; affected host report unit rc0, actual compile-link1.922568718 s/
146760 B target .070583855 s. Earlier direct ordinary not repeated.
Actual direct stable append first missing genuine sibling overlay
refusal retained, corrected5/5 positive target42 with 33 stable links/
33 constructed=destroyed/one rejected and35 exact matched mappings,
private/Strict refusals; actual targeted current host CLI fixture,
arguments and path conversion 3 TUs, link and target0 with assertions,
no PCH. Matching installed positive only target42. Original main
crosses deque to variant arguments.hpp6:2 in3.226648001 s;
original cxrt crosses is_same to remove_cv, type_traits_core16:1,
3.340480794 s,64 complete/0 omitted, same-type primary1/partial1,
18 type_traits findings, no object/link/target.
Separate actual original lowir_liveness.cpp prior CP35 matching CPU
Strict inventory10529 B failed line208:32 undeclared name in
3.123068503 s; no GPU/object/link/target. No full Native generation.

## CP37 actual cv composition, destination role and retained liveness

Actual cv composition ordinary4/4 and coherent19 differing paths,
7 CXX+link22.954300372 s/35740728 B maintenance producer, three
stamps unchanged; selected shared41→42, install1.265851761 s/
36389992 B, actual selected Strict11/11 and affected host report
unit rc0. Previous ordinary not repeated.
Real liveness production Native ordinary compile186416 B/80 inputs
crossed prior undeclared name. Actual stages provider46848 B,
stages_cpu first refused missing member, exact scalar correction
actual114776 B, matching lowir_cfg79992 B; four retained real
objects. Consumer/link actual accepted, first target3 retained.
Exact test-only expected row correction (no changed production)
consumer160096 B/71 inputs, internal14obj4896 relocation/
127088 B image, target42. 603 matched maps/releases122523 B,
six-block PHI/70 live IDs3 rounds/zero round1/3 cap refusals/
invalid indirect. Real ordinary Native result, no GPU or full Strict.
Original broad Program/Builder fixture unrun; no fake provider.
Actual current CLI destination role Native6/6 target42/4 exact
maps/releases, targeted host2 changed TUs plus retained verified
unchanged path_conversion object, target0 assertions. Original main
crosses variant to ranges3.779497979 s rc1, cxrt crosses remove_cv
to is_const5.401524365 s rc1, 64 complete diagnostics,14 type_traits
findings; no original object/link/target/full generation.

## CP38 actual unary type predicates and API header boundary

Actual unary predicate ordinary4/4 (17 static assertions and contrary
refusal), coherent17 differing CXC paths, 5 CXX+link21.865865794 s,
35783776 B producer, three stamps unchanged. Exact selected shared
42→43 one real header, matching install .653560756 s/36433374 B.
Actual selected Strict12 observations PASS (unary 3 primary/3
partial/15 concrete/15 values, exact const7/lvalue4/rvalue4 and two
affected same-type helper controls); affected host report unit actual
compile-link2.148370780 s/146760 B target .086890510 s rc0.
No prior ordinary or same-type entire gate repeated.
Actual CX API command source-boundary verified original call and
definition, 4 complete-header owners, removed only one incidental
8-edge include chain, no compiler/link/target in boundary check.
One actual original main crosses ranges to editor_semantic_delta
deque, 4.320326729 s rc1 no object. One causal actual original cxrt
crosses unary is_const to is_reference OR type_traits_core18:1,
3.877789712 s rc1 64 complete/0 omitted, 8 traits findings vs14;
actual unary3/3 concrete0/value0, source57, no object/link/target.
Distinct actual original lowir_use_def.cpp3955 B flags[] CPU
Native Strict compile-only rc1 4.631553476 s, 64 complete/0
omitted, first selected native_exception_base.hpp6:1 class scope,
unique_ptr16/utility11/traits8 etc. No object/link/target/GPU.
No full Native generation.

## CP39 actual reference OR, use-def closure, independent frontier

Actual ordinary reference OR 4/4, 13 assertions and contrary refusal.
Exact 23 differing paths once in retained configuration,169 CXX+link
79.392620385 s,35830424 B, three config stamps unchanged. Initial
selected install .640583195 s/36480363 B. Host new observation and
affected report units passed; initial selected Strict failed on
reference_or_patterns.hpp6:1 and ten aliases, no object. Actual
isolated observer first compile ambiguity refusal retained, qualified
compile1.908821916 s and stale CP28 object-list link refusal retained.
Only retained observer object plus actual 712 current engine objects,
link21.963726835 s, graph run .034450541 s observed all ten exact
OR triples, exact canonical expression/scope identities and missing
dependent placeholder valueType. Corrected narrow verified alias
placeholder path,1 affected CXX+link11.061024503 s, stamps3 unchanged,
same producer extent35830424 B; matching final install .765990648 s,
36480363 B. Actual selected Strict13/13 including nine refusals.
Actual original cxrt crosses reference OR to is_pointer_impl primary
type_traits_core20:1,3.253715093 s rc1/no object,64 complete/0 omitted,
traits findings8→7. Actual editor CLI declaration boundary verified
1018 files,72/9 complete owners,5 exact retained, no compiler/link/run;
actual original main crossed deque to event.hpp4:2 chrono,
4.517704320 s rc1/no object. Distinct actual unchanged lowir_use_def
ordinary provider compile-only2/2,59048/104160 B, retained true
original fixture and consumer compile/link/run4/4 target42,
13objects3172reloc82032 B,109 exact maps/releases9847 B. Prior Strict
refusal preserved; no full Strict claim. Independent original
lowir_register_intervals.cpp3949 B flags[] Strict CPU compile-only
rc1 3.179454866 s line32:24 undeclared name, no object/link/target/GPU.
No full Native generation.

## CP40 pointer predicate, borrowed logging, register intervals

Actual pointer ordinary4/4 (17 assertions and contrary refusal).
Retained coherent pointer-only producer exact17 differing paths,
5 CXX+link18.738541062 s/35875776 B,3 config stamps unchanged;
matching selected install .641414234 s/36526110 B,shared44→45.
Affected host report unit1.689031211 s/150856 B,target0 .079592950 s;
actual selected pointer Strict14/14. Original cxrt crosses pointer
primary/partial/wrapper to remove_pointer conditional_t type_traits
core22:1,3.502288573 s rc1,64 complete0 omitted,traits7→4, no object.
Native borrowed synchronous logging action actual9/9, 2 target42
and five refusals; actual current hosted fixture5/5 with 76 retained
dependency rows,3 affected TUs without PCH and 8 unchanged provider
objects/7 configured unchanged libraries. Original main crosses
chrono to bounded.hpp18:2 ranges via text/regex/config_patterns/
pattern_consumers/main25,4.020986499 s rc1 no object.
Register original two ordinary causal refusals at66:21 and73:5
retained; local exact heap order corrected actual ordinary production
81912 B,79 input IDs297501 B,2.463570925 s on matching final CP39.
Only matching providers and direct consumer compile, internal13
objects3763reloc94320 B,target42 .751981729 s,301 exact map/releases
67387 B,129 retained intervals from130 temps, six invalid controls.
Actual liveness input supplied, not recomputed. Verified register
source is archived, not included in actual CP40 pointer-only
maintenance producer; integration into next coherent candidate.
No Strict register or GPU claim, no full Native generation.

## CP41 remove_pointer and register integration

Actual ordinary remove_pointer4/4,12 declarations/assertions and
contrary refusal. Exact coherent22 differing paths including prior
ordinary-proven register production,117 CXX+link63.348254432 s,
35916936 B,three config stamps unchanged. Matching selected install
.621540601 s/36567611 B,shared45→46. Affected host report unit
1.763909346 s/150856 B,target0 .072379551 s. Actual matching Strict
remove_pointer13/13, including prior changed helper control and
nine negatives; no previous ordinary/register tests repeated.
Causal actual original cxrt reaches is_trivially_copyable typed
intrinsic selected type_traits_core24:1,3.411622098 s rc1,
64 complete0 omitted,traits4→2,no object/link/target.
Actual pattern CLI source boundary scans1021,17 remaining complete
owners,6 unchanged paths/causal chain,0 code actions. One original
CX main on matching CP40 crosses ranges to actual vendor json.hpp
327:5 undeclared name,4.008228025 s rc1/no object.
Distinct actual original leaf_register_assignment.cpp7838 B,
inventory flags[],matching CP41 Strict CPU compile-only refusal
3.763723170 s first source73:5 std::sort undeclared,no object/link/
target/GPU. No speculative fixes or repeat. No full Native generation.

## CP42 trivial copy, convertibility, leaf register assignment

Actual direct trivial-copy ordinary4/4,14 static assertions and
contrary refusal. Exact30 differing paths,including actual leaf
production proven in this checkpoint and existing wrapper refresh,
joint170 CXX+link97.427885621 s/35961392 B,three config stamps
unchanged. Selected install .666733546 s/36612606 B,shared46→47.
Actual new sparse observation host unit .807348272 s/61392 B,
target0 .005773803 s,affected report1.832860398 s/150856 B,target0
.071014977 s. Matching selected Strict trivial-copy12/12.
Actual selected convertibility ordinary source5/5 and installed
positive3/3,42 assertions/zero trait side effects/one actual
conversion, source/installed wrapper1692 B exact. Actual original
CX main advances vendor json.hpp327→3433:45 std::is_object<T>::value
undeclared nested name,3.897036523 s rc1,no object.
Actual causal original cxrt advances class to remaining
is_trivially_copyable_v variable template type_traits_core22:1,
3.512832988 s rc1,64 complete0 omitted,traits2→1,no object.
Actual ordinary corrected leaf_register_assignment production121616 B/
90 IDs349023 B/2.843051802 s matching CP41; retained with3 genuine
providers and actual expanded assertion-enabled unit,6/6,
internal21 objects4936reloc139648 B,target0 1.015737813 s,
374 exact map/releases67198 B zero outstanding,256 bound/257 refusal,
ABI/overlap/reuse/tie/duplicate/real composition/effects controls.
Liveness input supplied not recomputed, no Strict/GPU claim.
Distinct original lowir_live_borrow_uses.cpp11238 B flags[],matching
CP42 actual Strict CPU compile-only rc1 3.689411017 s,source188:37
instructions.rbegin() no member,no object/link/target/GPU. Advisory
analysis not source-language lifetime proof. No full Native generation.

## CP43 trivial copy forwarding, object trait and advisory borrow

Actual initial ordinary forwarding5/5 including runtime, physical
1112 B object has two inherited Bool integral_constant weak values,
not zero storage. Exact checked Bool L2R initializer-demand
correction,21 differing paths,retained4 CXX+link36.578447285 s/
36016640 B,three configuration stamps unchanged. Matching initial
install .858442876 s/36668070 B,selected count unchanged.
Actual ordinary physical/storage controls10/10 including main-only
and retained true address/reference storage with four real ODR
relocs; matching Strict forwarding12/12,affected report host
2.419583744 s/150856 B target0 .287010595 s. Actual is_object
ordinary5/5 and matching installed3/3,50 static assertions,
real object-pointer plus two nonobject fallbacks; no broad Strict.
Original main crosses is_object to json.hpp3805:35
is_default_constructible<T> undeclared,5.344615338 s rc1/no object.
Causal original cxrt crosses last type_traits_core variable template,
traits1→0,first utility_core.hpp8:1 move(T&&),3.526170751 s rc1,
64 complete/0 omitted/no object. No link/target.
Actual corrected advisory borrow ordinary production234640 B/94
IDs351537 B/3.059456110 s matching CP42; prior reverse/sort refusal
and provider min refusal retained. Exact provider scalar cap actual
140496 B,original unit376456 B/internal197016 B,target SIGILL
line83 (fixture missing intended pointer types); exact fixture-only
retry retained both objects,unit379176 B/86 IDs305067 B,link
21objects7468reloc201112 B,target0 1.631954425 s,444 matched
maps/releases51044 B zero outstanding,9 original advisory and6
pair-prefix cap controls. No source-language lifetime claim.
Final exact seven-path integration2 CXX+link7.041592232 s/
36003576 B,three stamps unchanged,matching selected install
.799209701 s/36655006 B. Prior actual trait/original gates tied to
initial tested producer,advisory integrated only after actual
fixture pass; no previous gate replay. No full Native generation.

## CP44 declval boundary, finite ordinary initialization and pp arithmetic

Actual source declval boundary11/11, independent source-selected
constructibility first refusal line32 bounded array. Exact30
differing paths,115 CXX+link63.003998266 s/36007800 B,three
config stamps unchanged; matching selected install .635052089 s/
36659788 B,shared47→48. Focused actual bounded parenthesized
scalar array9/9,target42 including64 bound and actual refusal
controls. Extended wrapper next line37 aggregate assertion actual
.432436211 s rc1,no object. Independent selected declval6/6;
causal original cxrt3.579135966 s rc1 first native_expected.hpp16:1,
64 complete0 omitted, later4 utility findings,no object.
Precise actual aggregate19 differing paths,193 CXX+link
86.140189186 s/36012048 B,stamps3,matching install .653399334 s/
36664036 B,focused10/10 actual. Full wrapper next refusal
.442583312 s overlay/type_traits22:73 flat arithmetic aggregate
constraint from actual DeletedArg,isolated same declaration/
assertion .386381461 s rc1 confirms,no object. Exact constructor
classification correction4 differing paths,1 CXX+link9.158880732 s/
36012048 B,stamps3,matching install .670832575 s/36664036 B;
dedicated constructor4/4 actual C++17/23 distinction, full
68-assert source wrapper5/5 and matching installed3/3, genuine
array/aggregate/construction semantics, no broadened Strict.
One actual original main now json.hpp3860:33 add_lvalue_reference<T>
undeclared nested name,3.919013754 s rc1,no obj/link/target.
Distinct actual original lowir_facts.cpp100323 B flags[], matching
final CP43 Strict CPU compile-only5.768618826 s rc1 source6:2
ostream missing,no obj/link/target/GPU. Distinct unchanged actual
pp_arithmetic.cpp5864 B flags[], ordinary initial CP44 compile
.290362366 s/4632 B,three real FUNC,no named UND; first observer
unnamed UND regex refusal no actual action, corrected actual
consumer10112 B .638098080 s/internal3 objects174 reloc16384 B
1.145166055 s,target42 .020888816 s,22 precedence/7 unary/35
binary actual controls with retained production. No Strict pp claim.
All three actual producer/SDK identities retained,no earlier
successful gates replayed. No full Native generation.

## CP45 expected alternative constraints and independent frontiers

Actual ordinary expected alternative semantics7/7, physical six
non-main symbols (four weak and two local constant array images).
Initial observer exact25 differing paths,169 CXX+link82.306873624 s/
36124640 B,three stamps unchanged,matching SDK .639043516 s/
36777419 B,shared48→49. New observer and report actual host units
passed. Strict actual refusal1.879737119 s expected alternative13:5
twice retains actual static storage demand, no object. Isolated
host precise actual graph: first observer-only escaping refusal,
retained current712 engine-object diagnostic compile1.819900815 s/
link23.395267147 s/target .051993630 s, four exact global demands
(inherited Bool false/true plus U64 and DispatchError valid),
assert4 and value2 exact consumed occurrences, actual prior global
identity overlap, no demand flags mutated. Exact narrow correction
11 differing paths,167 CXX+link92.813940356 s/36133752 B,3 stamps
unchanged,matching selected SDK .648466460 s/36786531 B.
Affected host units pass; actual matching Strict positive3/3,
only main,no UND,obj2168/image4096,target42,all validations and
2 missing precise Strict controls actual refused; ordinary corrected
positive3/3,obj1016 vs1904,two legitimate local constant array images,
no weak/UND; genuine cross-TU ordinary ODR4/4 with four weak1B
member identities per TU and 16 actual edges,target42. No runtime
expected/object or returned aggregate ABI admission.
Actual installed add_lvalue_reference positive3/3,source5/5 and
50 assertions; original main crosses json.hpp3860→3929:16
is_move_assignable,3.952156590 s rc1/no object. Causal original
cxrt3.707206777 s rc1 first native_expected.hpp15:1 empty struct
value_tag outside checked fixed fields,64 complete0 omitted,8
native_expected findings vs9,no object/link/target. Distinct original
controlling_expression.cpp15857 B ordinary Native compile4.389547202 s
70224 B. Actual matching provider token_kind compiled30496 B,
number_literal actual missing cfloat, text_literal unattempted.
Actual independent cxfmt_module_imports original ordinary
2.223288463 s rc1 find_first_of missing, no object/link/target.
Writer scope incomplete: actual writer538584 B and providers
compiled and rich consumer1074320 B/internal20objects16106reloc
430464 B linked,actual target SIGILL UD2 at0x41c921,no acceptance.
Source/drafts and actual raw preserved separately as incomplete;
not in this verified source snapshot or maintenance producer.
No full Native generation.

## CP46 checked writer integration and selected role refresh

Actual preceding CP45 incomplete writer raw retained separately.
Exact checked-lambda writer causal compile538784 B/166 IDs573568 B/
4.903991761 s,changed consumer1103800 B/164 IDs489803 B/
4.899067984 s,internal20objects16381reloc434560 B1.391312469 s,
target42 1.155140595 s,actual31480 B exact bytes/1642 writes,
198 matched mappings/releases203286 B zero outstanding,4 nested
cap+9 old controls. Actual retained type-columns and projected
policy objects unchanged, no adapter linked or Strict claim.
Distinct original now separated analyzer39834 B matching final
CP45 Native Strict CPU compile-only rc1 6.126429945 s first source
267:46–69 no viable call,no object/link/target/GPU. No full analyzer
proof. Verified 33 differing coherent paths, first actual6 CXX+
attempted link18.357520972 s rc2 from omitted write_lowir_facts_json
maintenance source inventory,prior producer36133752 B retained;
exact two Make source lists+observer no-action .361760800 s four
roles exactly once. Exact3 differing continuation2 CXX+link
8.247141931 s/36201576 B,stamps3 unchanged,six compiled objects
retained. Matching install .657804254 s/36857554 B,selected49
unchanged. Actual source view6/6 (1536 byte results,zero maps),
assignment5/5 (91 assertions),tags5/5 (ordinary constructor/layout
and negatives),matching installed positives each3/3; no prior
direct/negative gate repeat.
Causal actual original main3.866059774 s rc1 json.hpp4045:24
is_integral missing,formatter2.217753611 s rc1 source40:27–32
gap.substr no member, cxrt4.109016353 s rc1 native_expected.hpp18:1
union storage template,64 complete0 omitted,expected8→6, no objects/
link/target. Runtime union not admitted.
Independent number_literal.cpp changed cfloat source causal direct
rc1 2.392388634 s next written526:6 std::memchr undeclared,
no object, text_literal unattempted, source/runner/doc separate
incomplete scope not included in this producer/source snapshot.
No full Native generation.

### CP47 — verified ordinary maintenance scope
Exact ordinary candidate31 paths, retained10 CXX+link17.784783290s,
36,193,872B, three config stamps unchanged; selected install .613969493s/
36,851,582B with shared49→50 only native_expected_storage.hpp.
Actual memchr512 exhaustive+9 boundary, integral60 assertions, physical
substr selected exception provider with all six archive controls (two
retained/four resumed), retained phi7 cases target42, storage ordinary24
controls and physical layout; independent installed positives passed.
Storage whole LowIR completeness remains false; no Strict admission or
new cxrt probe. Actual separated analyzer Strict6.099655569s rc1 at408:33
lowir_phi_constants unresolved,prior267 crossed. Actual original
number_literal ordinary2.336104981s rc1 at571:29 strtold undeclared,
memchr crossed; no object, text_literal unattempted; incomplete3 separate.
Original CX main ordinary3.992663843s rc1 json.hpp4197:32 is_signed
undeclared; original formatter ordinary2.220918973s rc1 at42:12–14
std::string(tail) no viable call,substr crossed. No originals linked or
run. No full Native generation.

### CP48 — verified local mixed Strict and ordinary selected closure
Exact initial30 paths, retained11 CXX+link18.396961354s/36,360,496B,
selected install .639048857s/37,018,468B; affected mixed regions/report
host units passed, actual mixed initial refusal retained. Exact2 path
correction one CXX+link18.078602917s same physical size, matching install
.673092608s; actual mixed local Strict12/12, object2200B, target42 and
five negative controls, three active regions/read/write and nested
integer proof. No general runtime union admission. Exact original cxrt
3.580209493s rc1 complete64/0 omitted first native_expected16:1 void
storage template, mixed crossed; no object/link/target. Selected signedness
64 assertions and installed3/3, original CX main3.849510180s rc1
json.hpp4222:42 common_type undeclared, previous signedness crossed.
True ordinary formatter ownership Native+host target42, original formatter
2.189402306s rc1 line157:41–54 no viable function, prior string(tail)
crossed. True retained phi constants ordinary3/3, target0 and47 matched
allocations/releases; original analyzer Strict6.176889903s rc1 source451:38
undeclared, prior408 crossed, no object/link/target. Exact x87 selected
same-member10 paths1 CXX+link7.629841989s/36,378,208B, final install
.688967700s/37,045,215B, shared50 unchanged, all three build stamps unchanged.
Archive controls5/5 restored30396B; actual provider+consumer and installed
28 x87+14 prior binary controls target42. Original number_literal ordinary
compile PASS35112B2.290273058s and text_literal PASS23040B2.677325977s,
no product API closure/link/target. Prior formerly incomplete source3
separately archived as ordinary compile accepted/API closure pending;
not included in coherent producer. No full Native generation.

### CP49 — verified local fold, primary dependency and ordinary shift
Exact19 paths, retained28 CXX+link19.785521230s/36,377,976B, selected
install .793509371s/37,046,606B, shared50→51 primary-only header. Actual
retained unflagged fold4/4 target0,11 matched mappings/releases,
ordinary common_type7/7 and installed3/3 (56 assertions), primary and
public two-TU ordinary direct5/5 and installed4/4 target42, actual3 named
cross-TU edges. No full runtime template proof. Actual original analyzer
Strict6.081585999s rc1 native_vector.hpp382:5 static assertion, previous
451 crossed; no object/link/target/GPU. Original CX main4.021609963s rc1
json.hpp4300:34 remove_extent undeclared, previous common_type crossed.
Actual formatter borrow Native+host9/9, original formatter2.272453722s
rc1 line183 std::min undeclared, no object/link/target. Actual original
cxrt3.706565620s rc1 complete64/0 omitted first native_expected_primary
16:1 unexpected<E>, full umbrella absent from actual dependency.
Lexical original fundamental_type PASS6696B; initial interchange_float
count insert semantic refusal retained. Precise actual shift helper
compile/link/normal and child target42, exact 8MiB child-only limit
physical denied map12582951B and rollback, 33 matched mappings/releases
normal, all child allocations released. Observer-only replay no subprocess
replay. Subsequent original interchange_float58624B, utf816112B and
ud_suffix26072B compile accepted; identifier next rc1 line49:20 no viable
function, no object; no lexical API closure, link/target or Strict claim.
Exact shift5 paths retained1 CXX+link5.980415587s/36,373,768B, final
matching install .674072430s/37,042,398B, unchanged shared51 and3 stamps.
Previously compile-accepted number_literal3 remains separate API-pending
source, not included in verified coherent producer. No full Native generation.

### CP50 — verified ordinary cursor, selected traits and unexpected
Exact23 ordinary paths, retained28 CXX+link19.735344682s/36,373,912B,
three stamps unchanged; matching selected install .670566291s/37,043,667B
shared51→52 only actual native_unexpected.hpp. Actual retained fold-facts
cursor4/4 target0,34 exact map/releases, real132 visits33 candidates/66
skipped/33 nonbinary; original analyzer Strict6.236425988s rc1 source481:51
undeclared name, prior vector gate crossed, no object/link/target/GPU.
Selected min6/6 and array5/5 direct and installed3/3; actual original
formatter ordinary compile accepted54,792B object2.185301306s, one CXC
55 inputs, no link/target or full product admission. Actual original CX
main4.025228439s rc1 json.hpp4859:31 std::is_arithmetic missing, previous
array traits crossed. Actual unexpected ordinary5/5 direct and installed
3/3 target42; physical owner/record16/8, ctor12B MOVUPS16, getter9B,
whole LowIR incomplete explicitly retained. No Strict new runtime proof
or causal cxrt. Original identifier fixed table source9272B first
2.487616142s rc1 min missing; selected min matching causal retry
2.355273953s rc1 source285:9 std::equal undeclared,no object. Exact4
source/runner/fixture/doc separately incomplete, not in producer.
Previously compile-accepted number_literal3 API pending retained in prior
CP49 separate archive. No full Native generation.

### CP51 — verified ordinary selected equal and arithmetic
Verified equal6/arithmetic6 exact paths, genuine direct equal5/5 and
installed3/3 target42, seven written calls/eight groups/13+13 reads/
11+11 increments/five predicate calls, zero maps. Genuine arithmetic
direct6/6 and installed3/3 target42,62 constraints. Original CX main
3.917125282s rc1 json.hpp4951:27 std::is_enum undeclared, arithmetic
frontier crossed, no object/link/target. Actual distinct original
cxfmt_cpp20424B ordinary compile2.077312871s rc1 source4:2 missing
<cctype>, no object/link/target; prior module_imports not replayed.
Original identifier9272B ordinary matching selected equal accepted
590312B2.627171076s, real52 input identities1459726B/421 probes,
actual character_name/identifier tables and only runtime/ABI imports.
No API closure/link/target; exact source4 separate compile-accepted/API
pending (prior CP50 failed). Original analyzer max correction actual
ordinary6.668367867s rc1 source486:17–19 std::sort undeclared, no obj,
exact3 source/observer/doc incomplete separate, not in actual producer.
Physical maintenance candidate25 paths includes observer-only13 draft;
167 CXX+link104.933405536s/36,402,888B, stamps3 unchanged, matching
install .714995165s/37,073,762B shared52 unchanged. Both added/affected
host units passed. Actual first pure unexpected constraint Strict
refusal expected, but observer counter0 vs expected1 and seven findings,
no object/physical proof; prior/later not run. Observer13 source/raw
explicitly incomplete separate, no semantic suppression or verified
proof claim. Actual physically matching maintenance artifact/cache
retained with incomplete observer label; independent actual ordinary
gates verified. No full Native generation.

### CP52 — verified diagnostic observation, row order and retained lexical API
Physical coherent candidate30 paths,19 differing/11 retained,8 CXX+link
15.821346083s/36,394,184B, stamps3 unchanged; matching selected install
.780026638s/37,065,540B, shared52 unchanged. Corrected unexpected access
observer13-path source union actual3 intentional Strict refusal gates
verified observation only, errors8/9/9, prior first zero counters retained;
no demand removed, no physical/runtime proof. Both CP51 host units retained.
Actual reaching row-order local3/3 target42,132 row identities396 payload
135 maps/releases, no maps during sort; exact7 source/observer/doc union.
Original analyzer38440B optional typed export actual identity budget
refusal5.964574151s retained; actual ordinary compile without optional
export PASS1751472B5.257728571s/169 inputs562295B,110 undefined rows/73
project symbols remain, no analyzer Strict/link/target/GPU.
Selected enum direct and installed true target42,59 assertions; original
CX main3.969475100s rc1 json.hpp5084:20 std::inserter undeclared, enum
frontier crossed. Actual original cxfmt_cpp cctype include only reduction
proved exact source boundary; ordinary compile2.156183325s rc1 semantic
267:12–17 no viable function, no object/link/target.
Actual original char_classes preinclude refusal then exact cstddef
8123B actual PASS6896B1.282219391s,22 inputs; char-only3/3 target42,
actual retained combined8 original objects762864B+consumer40976B
20 objects/2701 relocations internal link639104B target42,39 groups,
24 physical APIs/84 typed matches,31 named runtime-only imports.
Prior validated number_literal3 and identifier4 scopes now admitted
into exact verified source snapshot alongside char4 and API3; physical
coherent producer still retains older number/identifier source versions,
no further producer rebuild or replay; actual ordinary API proof bounded,
not full lexical/preprocessor/Strict. No full Native generation.

### CP53 — verified scoped constraint-value and positional insertion
Exact22 coherent paths all differing, retained167 CXX+link84.213785192s/
36,394,432B, stamps3 unchanged; matching install .666839004s/37,067,173B
shared52. Both affected host observer/report units passed. Scoped actual
constraint-value pure/prior/later Strict3 remain intentional refusals;
actual new exact pure demand consumed, prior/later true address/ref
storage retention. Actual ordinary pure compile/readelf/link accepted
1504B/4096B, initial observer wrong JSON wrapper then exact missing-only
continuation retained6 actions, new9 passed; all3 targets42, prior/later
2016B obj/8195B image each actual1 named valid symbol+1 relocation, pure
no valid symbol/relocation. No old actual actions replayed, no unexpected
runtime Strict proof or causal cxrt.
Selected positional inserter direct6/6 and installed positive target42,
13 matched map/releases; actual original main3.946506682s rc1
json.hpp5334:22 std::u8string_view missing, previous inserter crossed.
Actual formatter joined-operator Native+host5/5; original cxfmt_cpp
2.290204466s rc1 semantic297:34–36 std::count undeclared, previous267
crossed; no original object/link/target. Original string_concatenation
ordinary32528B2.290812430s, retained6 actual provider API3/3 target42
19 groups+3x32 piece reuse, exact actual16obj image610416B, no original
provider replay/whole lexical Strict claim. Stack epoch packed source
exact4 incomplete: actual original provider rc1 2.661953555s source71:37
map.at missing, prior vector<bool> crossed, no object/link/target.
Actual configured cache maintains earlier source+unit4101/4625B equal
precise preimages, canonical incomplete4394/6748B separated; no revert
or hidden inclusion. Prior number/identifier still older in physical
maintenance producer per CP52 actual API proof scope. No full Native
generation.

### CP54 — verified ordinary selected count and Linux JSON path
Exact9 physical differing source overlay (count7 plus post-tokenizer
compile-only observer/doc2, separately pending API). Actual Make0 CXX
+1 retained link6.439052712s/36,394,432B unchanged size, stamps3; selected
install .648025365s/37,067,772B shared52 unchanged. Actual selected count
direct7/7, installed4/4 target42,8 controls, bytes/input path zero allocation
and owned path6 matched maps/releases. Actual original cxfmt_cpp
2.198680103s rc1 source306:44 invalid compound assignment out+=newline,
prior count crossed. Native Linux JSON actual helper4/4 target42, 4 matched
maps/releases,18 filesystem syscalls zero; true hosted vendor target42
roundtrips5 lexical NUL1 invalid UTF8/nonstring, actual compile-link
5.075055433s/600032B. Actual original main3.909067213s rc1 selected
native_vector.hpp382:5 static assertion, prior u8string_view crossed;
no original object/link/target. Actual original post_tokenizer ordinary
accepted37536B4.810253685s/113 inputs423698B,557 calls,35 template
instances; further true imports unresolved, no API closure/link/target;
exact2 observer/doc separate compile-accepted/API pending. Actual
incomplete stack epoch checked lookup crosses prior map.at to
source99:5–7 sort missing, rc1 2.665463382s; source+unit/observer/doc4
separate, actual configured source+unit older precise4101/4625B preimages,
canonical4819/8325 retained, no hidden product inclusion. No next
Strict enrollment, no causal cxrt or full Native generation.

### CP55 — verified stack detector and source-boundary diagnostics
Actual stack epoch provider ordinary PASS109416B2.592580058s/85 input
identities341345B; real retained extended unit3/3 target0,66 reverse
blocks264 instructions,66 complete row/location checks and prior cases,
376 exact maps/releases164800B zero residue. Prior packed and lookup
refusals retained; exact4 source scope now integrated. No full analyzer
or Strict admission. Actual real formatter line-gap append scope passes
source-boundary/fixture; causal original layout2.306179039s rc1
source311:47–50 .find(char) missing, no object/link/target. Independent
vector<bool> candidate actual ordinary compile ACCEPT13960B .957126085s
zero diagnostics, observer rc1 precise nonreproduction; not a confirmed
product static assert cause, no link/target/main replay.
Actual physical coherent19 paths all differing includes incomplete
source diagnostic enrollment12,168 CXX+link84.207576457s/36,427,648B,
stamps3 unchanged, selected install .656183740s/37,100,988B. Both host
guide/report units passed, first source-enrollment actual Strict refuses
but unexpectedSourceConstructors0 vs expected1, no further six controls,
object/physical proof/link/target. Exact12 CXC and six CX negative source
fixtures/doc7 separately incomplete, actual physical maintenance compiler
cache explicitly labeled enrollment incomplete. No runtime proof.
Original IdentifierTable ordinary actual compile PASS55256B2.405969657s
and actual API consumer49488B2.404253193s; actual link rc1 1.374366580s
ordinary relocation cannot address TLS, retained old Arena PC32 vs current
TPOFF32 physical evidence. No target or provider replay; exact4
observer/doc/fixture separate compile-accepted/API-pending. Prior
post_tokenizer original pending CP54 remains separate. No full Native
generation.

### CP56 — verified diagnostic context, selected find and retained TLS ABI
Actual physical coherent36 paths,27 differing/9 retained,187 CXX+link
91.191560879s/36,432,440B, stamps3 unchanged, selected install
.691341774s/37,106,039B. Physical candidate includes incomplete enrollment
12 and exact designated correction. Host-only genuine diagnostic raw
constructor predicate identified designated member init; actual selected
source gate crosses ctor/getter, unexpectedSourceInitialized0 vs expected1,
no six further diagnostic controls, no object/link/target/runtime proof.
CP55 actual host units retained, no rerun. Independent bounded class
static_assert diagnostic context five actual controls passed; actual
original CX main4.042882712s rc1 native_vector.hpp382:5 now genuine note
std::vector<bool, std::allocator<bool>>, confirms actual instantiation;
no original object/link/target. Verified independent context12 source
partition: toolchain.cpp only exact5 measured note-insertion lines applied
to unique context of last verified CP53 producer source, incomplete
observer-dependent changes excluded; selective PR source partition was
not separately built, full physical integrated candidate preserved.
Selected counted char find6/6 and installed3/3 target42, zero allocation;
actual causal original layout cxfmt_cpp2.321441339s rc1 line337:56 no
viable std::string(source) call, prior find crossed, no object/link/target.
Original unchanged Arena necessary current ABI recompile4520B
1.484901082s, six TPOFF32/TLS and no PC32; retained IdentifierTable
consumer+provider exact missing-only actual link1.481891571s target42
.027048700s,61560B image/911 TLS relocs,19 groups and1100 insert/relookup,
verified API now includes prior4/current3 precise fixture/observer/doc.
No prior compile or provider replay. Original lowir_copy_lifetime
consumer ordinary accepted131592B2.762318111s,92 identities334526B,
31 undefined including four true project symbols, no link/target/Strict;
exact2 compile-accepted/API pending separately. Prior post_tokenizer
CP54 pending separate. No full Native generation.

### CP57 — verified exact source enrollment diagnostic
Exact12 source union carries prior enrollment with local Block correction2,
actual2 differing/10 retained. Initial orchestration binary-size assertion
token typo refused before source overlay/Make (no actual build actions);
exact corrected preflight then sole retained1 CXX+link27.248932490s/
36,432,440B stable extent, stamps3 unchanged. Matching install
1.142612205s/37,106,039B. Actual exact source enrollment diagnostic all7
intended refusals pass: positive source shape layout/ctor/getter/init/
guide/destination1, reads2, enrolled1, demands2, explicit fieldwise
physical/ABI lowering unsupported main8:23, no object/physical validation
link/target. All six real CX negative controls execute and refused,
zero admission; previous CP55/56 counter refusals preserved. Exact
CXC enrollment source/observer12 including actual full integrated
toolchain now verified diagnostic-only, previous independent context
selective note source remains true. No runtime unexpected proof, no
causal cxrt or original main replay. Actual formatter empty layout
boundary20236→20208B, one exact existing helper call, other bytes unchanged;
causal original layout2.132473135s rc1 selected native_optional.hpp42:28
deleted assignment, prior337 crossed, no object/link/target. Original
pp_lexer ordinary2.560981596s rc1 source255:13–15 std::upper_bound
undeclared, no object/link/target; exact observer/doc2 incomplete
separately. Real unchanged lowir_memory_copy_facts ordinary provider
PASS51240B2.369850427s/82 identities310830B, zero project UND, 27 runtime
undefined; no API/target/link, exact2 pending separately. No full
Native generation.

### CP58 — verified ordinary selected upper_bound and packed bool
Physical coherent12 exact paths differing,3 CXX+link17.230343078s/
36,432,440B unchanged size, stamps3. Matching install .712891413s/
37,120,359B, selected vector header exact3→4 adding native_vector_bool
12891B only, shared52 unchanged/no new provider. Actual upper_bound
direct5/5 after exact observer-only retained3 + missing two negatives,
no positive replay; actual13 groups770 offsets6165 comparisons/2087B
matched map/release, installed3/3 target42. Actual original PPLexer
ordinary accepted120952B2.679645224s,65 IDs224534B/623 probes,621 calls
21 templates, physical520 EH TPOFF32; no link/target, exact2 original
runner/doc compile-accepted/API pending separate. Actual packed bool
ordinary direct7/7,23 matched maps/releases1729B,1025/1033 bits129/130
payload; genuine child-only16MiB RLIMIT failure map33554471B ENOMEM
and rollback, target42, true negative controls; selected installed3/3
target42 same physical behavior, no negatives replay. No broader Strict
vector acceptance (actual Strict refusal); actual original CX main
4.068283781s rc1 json.hpp6632:13 std::advance undeclared, bool guard
crossed. Actual current formatter role source boundary passes but
true hosted target-6 expected layout fragment missing. Original
layout CP57 2.350772842s vector<bool,allocator<bool>> refusal, then
actual matching packed SDK with same unverified role source
2.330815748s rc1 source340:29 s.rfind missing; no original obj/link/target.
Exact role4 source/test/doc incomplete separate, non-verified role.
Memory-copy existing original unit compile2.574387451s rc1 source5
make_instruction undeclared, retained actual provider untouched,
no object/link/target; exact2 incomplete separate. Prior copy_lifetime
and post_tokenizer API pending remain separate. No runtime Strict
admission, no cxrt or full Native generation.

### CP59 — verified retained memory-copy unit, fieldwise ordinary pending
Actual CP57 unchanged memory-copy provider51240B retained, precise
CP59 test-only real Instruction construction correction; actual unit
3/3 PASS, consumer99416B2.596013647s, exactly one named project UND
provider, actual internal link18obj2201reloc65920B target0 .020631746s,
2 matched map/releases494B. Old genuine unit compile refusal retained.
Exact prior observer/doc2 plus corrected unit/observer/doc3 verified;
no production source change, no provider replay.
Physical coherent16 paths all differing includes incomplete ordinary
unexpected fieldwise plan11; 72 CXX+link54.615937747s/36,460,712B,
stamps3 unchanged; selected install .685906094s/37,148,631B. Actual
ordinary positive fixture compile accepted3776B .657704337s, but
actual plan/load/store/getter telemetry all0 vs expected1/2/2/2.
Stopped before physical/link/target/no-plan controls. Exact11 source
separate incomplete; physical producer/cache labeled incomplete.
No runtime/Strict acceptance, no old Strict or source/main/cxrt replay.
Actual original PPLexer punctuators ordinary accepted34520B2.674900273s
61 deps194869B, five strong definitions,36 physical EH TPOFF32 refs,
remaining real project imports not closed, exact2 observer/doc
compile-accepted/API pending. No link/target. Actual formatter hosted
fixture-only diagnostic compile accepted109912B, same21 retained actual
objects, link1112216B, target-6 exact expected `sum: (in a: int, in b: int) -> int = {`
vs produced `sum: (in a: int, in b: int) ->int={return a+b;}`, observer
rc0 diagnostic only, no role pass or source product changes. Prior role
incomplete4 plus new diagnostic3 separately preserved. No full Native
generation.


### CP60: verified bounded ordinary fieldwise, reverse view search and iterator advance

The previous CP59 fieldwise ordinary compilation produced no plan because
the selected freestanding route also sets the hosted environment bit.
Actual CP60 route correction plus the existing exact eleven-path plan
compiled in .552034007s, object2184B, telemetry1/2/2/2; eight exact
width1/8 memory ranges, main71B, no calls/padding/SIMD, true internal link
.277342658s (2 objects/6 relocations/4096B), target42 .012581172s.
Two actual fallback compile controls had zero counters. Whole facts remain
false; this is scoped ordinary Native only, not a Strict runtime admission.

Actual reverse char view search direct6/6 and installed3/3, zero allocation.
Actual finite iterator advance direct7/7 and installed3/3, unsupported
distance/category and Strict refusals, contained invalid input SIGILL;
positive7 matched maps/releases473B. Actual original main crossed advance
to json.hpp6926:44 no viable string input-adapter call, rc1 3.954154217s;
actual original formatter crossed rfind to cxfmt_cpp.cpp355:28 no viable
assignment operator, rc1 2.345360131s; no objects, links or targets.
Configured maintenance source exact19 paths,10 changed/9 retained,
1 CXX+link18.410301352s, compiler36460712B, three unchanged stamps,
matching install .660427495s/37151085B, shared52/vector4 unchanged.

Original TranslationReader ordinary compiled34888B in 2.327243340s, but
no API link/target; original memory initialization copy compiled73368B in
2.646191221s, two project imports remain, no API link/target. Both exact
observer/doc2 partitions are compile-accepted/API-pending. Hosted formatter
inline-function correction actual targeted compile/link passed but target-6
next old separate-statements newline assertion; candidate and prior role
scope remain incomplete. Actual layout diagnostic used that hosted-unverified
source. No full Native generation or Strict-runtime claim.


### CP61: exact Strict source rules only and ordinary selected iterator range

Actual coherent eight distinct changed source paths, six CXX+link
21.571037595s, compiler36486528B, three unchanged configuration stamps.
Matching selected install .655593314s/37177877B; header count52/vector4
unchanged. New source rule diagnostic seven actual controls: positive
.217989889s rc1 sole CXN0001 pending physical/ABI, source1/1/2/1/2,
enum1/wide1 and all physical flags false; six genuine refused controls
zero new source-rule counters, no objects, no link/target. Source-only
scope accepted; no Strict runtime/physical/ABI proof.

Actual selected begin/end ordinary direct6/6, real dependent rvalue
adapter and runtime container/array identities, missing begin/end and
Strict refusals, actual6 matched maps/releases385B. Matching installed
3/3: compile8.979371202s/link3.762371601s/target42 .089775219s,
object87248B/image45168B,10 objects/1565 retained relocations.
One actual original main crossed prior string_input_adapter_type to
json.hpp8250:9 undeclared errno (errno = 0), rc1 4.333399932s, one
complete diagnostic/zero omitted, no object/link/target.

Original literals compiled43512B ordinary2.909248637s, three strong
exports; unchanged local decoder provider compiled115336B ordinary
2.766026511s, one project call_boundary import remains. Both separated
compile-accepted/API-pending2 scopes, no link/target/replay. Hosted
formatter targeted flat-object candidate actual compile/link but target-6
layout is not stable; current and prior role/inline/diagnostic scope
incomplete, no new original layout attempt. No full Native generation.


### CP62: retained producer, exact dependency and source diagnostics

No changed compiler product source, no new compiler build or SDK install.
Actual matching CP61 producer36486528B/selected SDK37177877B preserved,
see cp62-retained-cp61-producer-provenance.json. Actual original main
with exact owned JSON profile explicit <cerrno> crossed errno to
json.hpp9940:20 undeclared std::back_inserter (BSON reader), rc1
4.197680923s, one complete/zero omitted diagnostic, no object/link/target.

Actual original classification stages.cpp ordinary compiled46848B
in 5.087340904s, only project classify_cpu/flow_cpu imports; actual
unchanged LowIR program.cpp compiled351288B in 2.616795132s with
call_boundary strong and two project imports still unclosed. Separate
compile-accepted/API-pending exact2 each, no links/targets or providers
replayed. No broader CPU/GPU/Strict admission.

Actual Hosted fixture diagnostic reproduced contracts_and_inspect
spacing idempotence (pre (x) becomes pre(x), same post spacing);
observer identifies true failure, no product pass. Actual source
counted-gap boundary exactly four conversions and causal original
ordinary advanced to old.starts_with line357:21, rc1 2.117383691s,
no object/link/target. Diagnostic and boundary observers/docs are
evidence only of the current Hosted-incomplete source, not independently
verified product; exact full actual source/fixture held separately.
No new physical/ABI proof, no full Native generation.


### CP63: exact pre-optimization witness only, selected string view and back inserter

Actual 17 distinct changed source paths, six CXX+link22.288298814s,
compiler36515320B, three unchanged stamps; matching selected install
.690925525s/37208615B shared52/vector4 unchanged. Actual maintenance
host mutation14 target0 compile-link2.687071667s/image1207240B,
target .008478310s; report unit1.623635373s/163144B target0 .070192689s.
Actual exact source positive .230575439s rc1 sole pending machine/ABI,
validatedLowIR true, plan1/regions4/loads2/stores2/read2/compare2,
fields4/4/int2/2 enum1+wide1, CFG7blocks38instr39nodes38edges.
Six genuine negative diagnostics zero new pending and no LowIR; no
objects, machine/ABI proof or Strict runtime admission.

Actual starts_with direct6/6 and installed3/3,16 assertions, zero
allocation, actual target42; back_inserter direct5/5 and installed3/3,
counted7 attempts4copy2move1 exception,13 matched maps/releases919B,
actual target42. Actual one original layout advanced to prev.back()
line392:38 missing member, rc1 2.373157533s; actual one original main
advanced to json.hpp13588:24 std::is_base_of undeclared nested-name,
rc1 4.162238821s. No objects/link/target.
Original lexical hints actual2.588228406s rc1 vector emplace_back
missing source33, separate incomplete2. Original NameTable compiled
51184B in 1.635596147s, two genuine constructor exports, one project
Arena::allocate_slow import, separate compile-accepted/API-pending2.

Cumulative actual Hosted formatter role/inline/flat/gap/compact contract
corrections now pass all four targeted real tests (cpp2-contract-layout,
cpp2-function-contracts, cpp-contract-layout and cpp2-layout) target0;
retained19 objects/audit3734 dependencies and two fresh product objects.
Prior actual failed assertions preserved as separate historical receipts.
This is bounded Hosted maintenance only, no full Native formatter or
full Native generation.


### CP64: bounded lexical pair and retained Program/NameTable, selected APIs

Actual coherent19 exact differing paths, one CXX+link6.407171234s,
compiler36515320B, three unchanged configuration stamps; selected install
.862016792s/37209287B, shared52/vector4 unchanged. Actual owned lexical
run boundary3/3 all six groups, seven push sites, 64 growth per field,
18 matched physical maps/releases6750B. Actual corrected original hints
compiled137288B in 2.581808705s,64 IDs199423B/673 probes,512 EH TLS,
nine actual project imports remain; tested owned pair verified, no whole
lexer/API closure or Strict claim.

Actual retained Arena/Program/NameTable three originals, no provider
replay: direct consumer2.602648278s/50776B/81 IDs306030B, actual
internal link1.420087639s/20 objects/4799 final relocations (5168
checked), image135552B, target42 .038413840s,17 exact maps/releases
77951B. Actual 700 names stable IDs/growth/counted NUL and eight
call_boundary cases, ten project imports physically resolved. Bounded
retained API closure only, no general mixed-ABI or analyzer admission.

Actual selected front/back direct8/8 including two contained runtime
SIGILL and empty constexpr refusals, Strict refusal; matching installed
3/3 target42, zero allocation. Actual is_base_of direct5/5 and installed
3/3,29 assertions/true canonical classes, incomplete derived and Strict
refuse, target42 zero maps. Actual original layout crossed front/back
to std::move(gap) source395:23 undeclared (no direct utility include),
rc1 2.334491893s; one actual original main crossed is_base_of to
json.hpp14228:25 std::next undeclared, rc1 4.139297790s. Both no
objects/link/target. No new Strict runtime proof or full Native generation.


### CP65: bounded retained8 composition and iterator next; machine emission pending

Actual coherent19 paths all changed,6 CXX+link22.036031633s compiler
36530416B/stamps3 unchanged; selected install .664219186s/37224893B,
shared52/vector4. Physical producer explicitly includes incomplete
machine8 witness. Actual host machine20/report target0, compile-link
1.328535559s132080B and 1.665378551s163144B. Actual Strict first
positive rc1 1.366743065s, no object/typed/deps/facts emitted.
In-memory validatedLowIR/Machine/Object/ABI true, machine71B20instr,
4 regions/2loads/4stores/2compares/4branches/3returns, staged2184B,
errors0/accepted false. Exact legacy checked_body_and_object predicate
!unexpected_source_enrollments still conflicts with observed enrollment1.
No physical emitted object, link/target, negative control runs or
runtime admission; exact incomplete8 source and raw separate. No retry.

Independent actual retained8 composition3/3, consumer3.217942628s
276712B/94 IDs346995B; internal link2.369002731s/25obj8482 relocs
10629 checked/233856B; target42 .289033190s,74 matched map/releases
47786B. Actual ten project edges,270 scoped matching weak material,
three literal references, selected additive headers/TLS,8 copy rows,
3 init/1 local/1 stack and range/invalid/uncertain/unplaced cases.
Prior pending copy-lifetime/init/local-decoder two paths each now
bounded real proof, no provider replay, no full analyzer/blanket ABI.

Actual iterator next direct6/6 installed3/3 target42, six matched
maps/releases390B, original and returned iterator counts verified.
One original main advanced to json.hpp14334:38 std::reverse_iterator<Base>
undeclared, rc1 4.081387893s, no object/link/target. Exact utility
include boundary20906→20925B and one actual original layout causal
compile11.888061992s rc1 source397:9 advance(out.gaps[i]) no viable
function; no object/link/target, no new formatter proof.
Original line splice ordinary40200B accepted2.295841400s, separate
compile-accepted/API pending2, no link/target. No full Native generation.


### CP66: actual bounded local unexpected Strict end-to-end proof

Coherent exact10 paths,4 physical changes/6 retained; one CXX+link
19.754061847s compiler36534512B,3 stamps unchanged, matching SDK
.835054628s/37232083B shared52/vector4 unchanged. Actual affected
host report unit compile-link1.772529861s/167424B target0 .072962587s;
prior machine20 unit genuine retained, never replayed.

Reconciliation removes legacy zero-enrollment conflict only for exact
source/LowIR/machine/ABI witness. Actual strict-fieldwise rc0
1.676920266s, emitted object2184B/typed41303B/dependency19723B/
compile42060B; accepted true errors0, actual machine71B20 instructions
and 20 MIR, 4 regions/2 loads/4 stores/2 compares/4 branches/3 returns,
CFG7 blocks39 nodes38 edges. All LowIR/Machine/Object/ABI validated.
Four physical inspectors actual rc0 (main-only, no undefined or text
relocations), internal link .284827800s 2 objects/6 relocations/image
4096B actual validated inputs+image; target42 .006711458s. Six genuine
source controls all rc1 .242218269/.224980597/.242378181/.208249856/
.224450046/.227722180s, zero new witness and no objects. Whole advisory
complete=false retained; no broad strict, general expected class or
whole self-bootstrap admission. Prior actual failed CP65 emission retained.

Selected reverse_iterator direct7/7 and installed3/3; authentic pointer,
vector/map and counter identities, forward/packed/map arithmetic and
Strict actual refusals,4 matched maps/releases292B, target42. One actual
original main crossed reverse_iterator to json.hpp17524:28 missing
std::is_trivial<CharType>::value, rc1 3.778928039s, no object/link/target.
No original cxrt replay this checkpoint.

Original lexical state columns ordinary58448B/2.227432068s and prior
line splice columns ordinary40200B/2.295841400s accepted; cumulative
4-path compile-accepted/API-pending evidence. Original LowIR overlap
ordinary83992B/2.696962341s, two project imports, separate pending2.
Actual formatter borrow boundary exactly one call and one original
layout ordinary accepted201696B/2.578848340s,59 dependency inputs,
23 physical imports including project indentation/lex_cpp; no link/target
or Strict. Separate actual CX layout3 compile-accepted/API-pending
source/runner/doc; no full product/generation.


### CP67: scoped memory transfer and selected is_trivial; originals still refuse

Actual coherent six changed paths (selected header and test/docs),
actual Make0 CXX+1 LINK8.011705516s physical compiler36534512B,
three stamps unchanged; matching install .635219673s/37232378B
shared52/vector4 unchanged. No full compiler rebuild.

Actual retained6 memory transfer composition3/3. One consumer
2.556048722s/213680B/88 IDs338121B, internal link1.725714539s
23obj7016 retained relocations8321 checked/image192896B, target0
.120097225s,36 exact maps/releases13980B. Existing14 range and ten
actual observed controls, two named consumer project imports resolved;
no provider replay, no blanket ABI/Strict/analyzer proof. Prior CP66
actual transfer provider observer/doc now bounded proven.

Actual selected is_trivial direct5/5 and installed3/3,25 assertions
and768 byte round trips for all three scalar char types, inline byte
load/store no memcpy runtime or memory allocation; incomplete and
Strict refuse. Matching installed compile2.671761613/link1.602518760/
target42 .031734964s. One original main crossed to json.hpp19687:17
std::prev(this->end()) undeclared,4.096274096s rc1 no object/link/target.

Actual original CXC dev/cxc.cpp95015B selected CP66 Strict rc1
9.040433412s,716 inventory TUs/14425399B; first char_traits_core.hpp13:1
class outside checked fixed scalar-field scope. Actual original CX runtime
rc1 3.781515421s,64 complete/0 omitted, first native_unexpected.hpp12:5
CXN0001 retains actual static storage demand (prior1/final1/new0/
consumed0, source59/functions0, enrollment/LowIR/machine0, all validated
false). No outputs/links/targets/fallback; distinct diagnostic-only
receipts, CP66 bounded proof remains valid.

Original horizontal whitespace runs ordinary39720B/2.050266850s
actual accepted but one project gpu_backend_built import, cumulative
lexical columns/siblings compile-only separate6. Actual original
formatter lexer unchanged12032B rc1 2.231707408s source135:16 std::move
undeclared, no output/link/target, separate refusal2. Prior actual layout
compile-only remains pending. No full Native generation.


### CP68: exact expected-primary constraint origin diagnostics, selected prev

Actual matching coherent14/14 differing, actual167 CXX+link86.262202400s
(semantic unit graph header fanout), compiler36562112B/stamps3 unchanged,
selected SDK .645241113s/37261287B shared52/vector4 unchanged. Host
origin unit compile-link .897010423s/88240B target0 .006825118s; report
unit1.714453030s/171520B target0 .077827305s.

Actual focused origin/prior-address/later-reference all rc1
.924696490/.646020167/.666453771s and genuine observed counters.
Origin/later observations2 complete2 value1/error1 new2 selected2
other0 prior0 final2, linked unexpected prior1/error1. Prior-address
new1 selected1 other0 prior1 final2, value selected1/error0 linked0.
All unexpected prior1/final1/new0/consumed0; no removal or runtime.

Actual original cxrt causal rc1 5.475910571s64 complete0 omitted same
first retained static demand. Observations2 value1/error1 complete2,
new4 selected2 other2 prior0 final2 each selected1/final1, linked
unexpected prior1/error1. Unexpected prior1/final1/new0/consumed0.
Distinct other demands retained. No object/link/target or demand mutation,
no general admission/physical proof. Verified diagnostic observation only.

Actual selected prev direct7/7 installed3/3,12 actual const-key pair
append/duplicate position shape,7 matched maps/releases633B, target42.
Forward/packed/output categories and Strict actual refusals.
Actual original main crossed to json.hpp19837:40 std::distance(first,last)
undeclared, rc1 3.959882869s no object/link/target.

Original unchanged lowir_dead_values ordinary45288B/2.606664041s,20
runtime-only imports and physical global, unit not linked, exact2
compile-accepted/API pending. Actual corrected physical_decimal_runs
ordinary43496B/2.157264002s, one project gpu_backend_built import;
exact3 source/observer/doc remains API pending (focused fixture unrun/
uncanonical). Prior siblings6 pending; no unverified source entered
coherent producer. Actual formatter explicit utility boundary12032→12051B
and actual original lexer advanced to source201:34 find("*/",p+2)
no viable function, rc1 2.226120431s, no object/link/target.
Cumulative lexer incomplete source/evidence separate. No full Native
generation.


### CP69: focused expected-primary demand consumption, selected substring/distance

Actual coherent19 differing paths,167 CXX+link170.562491891s, compiler
36567272B, stamps3 unchanged, SDK .966857565s/37268776B shared52/vector4.
Actual host observer1.406714746s88504B target0 .014106066s; report
2.021170229s171520B target0 .096683909s.

Actual focused15 actions: Strict origin/prior/later actual rc1
1.236427220/.693448181/.755376513s; exact expected consumed2/1/2
remaining0, value/error1/1,1/0,1/1; unexpected consumed1/0/1,
prior/final retain where genuine prior/later ODR use. All Strict
runtime expected still refused. Ordinary origin/prior/later actual
compile .033767639/.073228345/.032682604s objects2240/2776/2776B;
actual physical ELF origin no selected valid symbol, prior/later
preserve real symbol/relocations; link .367510255/.373581422/
.286877521s each2 objects11/13/13 relocs image4096/8195/8195B,
targets42 .021245551/.012016592/.009120300s. Actual original cxrt
rc1 3.714301577s64 complete0 omitted, same first native_unexpected
retained storage demand. Observations new4 selected2 other2,
consumed0 remaining4, unexpected prior/final1 and consumed0.
Distinct unrelated original demands correctly remain. No broader
runtime expected or ABI/Strict admission.

Actual selected counted substring find direct6/6 installed3/3,
22 assertions and zero allocation, updated old unsupported three-arg
control and Strict refuse. Actual original lexer crossed comment find
to source234:53 std::string(source.substr(...)) constructor no viable,
rc1 2.242231549s no obj/link/target. Actual distance direct7/7
installed3/3, linear/random counts, ordered map extent5/offset3 and
10 maps/releases809B target42; actual unknown/output/unsigned-difference
and Strict refuse. Actual original main crossed to json.hpp22164:33
std::decay<ValueType>::type undeclared nested-name, rc1 4.089288882s
no object/link/target.

Original cleanup exit paths ordinary45280B2.765432675s accepted,
26 runtime-only UND, retained unit not yet linked, separate pending2.
Actual retained decimal consumer63240B2.410948480s compile accepted,
historical preflight correction passed; subsequent observer rejects
unclassified current iterator_core extent5300B vs previous3490/4011,
no link/target and no provider replay. Separate pending new3 plus
previous lexical9. Current formatter cumulative lexer still incomplete.
No full Native generation.


### CP70: selected Linux runtime object ABI routing; bounded retained APIs

Actual coherent six differing source paths, one CXX+link19.220730692s,
compiler36567296B/stamps3 unchanged, SDK .677055720s/37269125B.
Initial actual ordinary fixture rc1 .013628434s missing noninstalled
private header; exact fixture-only correction to actual selected cstdint
293B, no new compiler build/package/provider. Original refusal retained.

Corrected same producer actual13 ABI route actions: ordinary .o,
report .obj and LTO .o compile .024044912/.113441865/.035737853s,
objects2424B each; actual ELF all rc0 and TPOFF32 top14/payload1/
selector1/marker4. Internal links .267522928/.268824661/.273923286s
each3obj144reloc/12416B,61 TLS relocations/2 EH members/10 thread-state
symbols, validated inputs/images, targets42 .006580345/.006796773/
.011349233s. Foreign selected target rc1 .002939590s. Actual changed
Strict .o suffix-controls orig/prior/later all rc1
1.034473018/.711537899/.665917655s, exact CP69 narrow demand behavior,
no old ordinary or .obj replay. Actual original cxrt now advances
past retained demand: rc1 3.774583991s64 complete0 omitted first
native_unexpected.hpp11:1 template outside checked scope, expected
consumed2 remaining0, unexpected consumed1 prior0 final0, no emitted
object/link/target or broader template/runtime proof.

Actual retained cleanup original unchanged unit3/3 consumer
3.626408962s/185872B/90 IDs321164B, genuine retained45280B provider,
internal1.191172306s18obj2797reloc2943 checked/image82304B, target0
.023737112s,7 exact maps/releases1481B. Actual Resume/Return/Jump
omission/limit truncation asserts. Prior compile-only cleanup now
bounded API closure, no provider replay.

Actual previously accepted retained decimal consumer63240B continued
without any repeat. Missing internal link1.449486132s image69744B/
13obj3305 checked2701 applied1153 TLS, target42 .081401521s, 12
groups/64 growth,26 exact map/releases3578B, actual typed API calls
5/1/6/3. End-summary-only TypeError (marker timer shadow) after
all genuine actions/checks; raw retained, read-only reconciled
observation-reconciled.json62617B, wall null, missing real action
durations sum1.530887653s. Exact corrected observer, prior decimal
source/observer and fixtures/docs, no full lexical or backend proof.

Selected decay actual direct6/6 installed3/3,23 identities and
actual array/function pointer behavior, one map/release56B, target42;
two contradictory negatives and Strict refuse. Actual original main
advanced to json.hpp23749:23 std::is_scalar<ScalarType>::value undeclared,
rc1 4.069926042s no object/link/target. Actual lexer raw delimiter
boundary12109B and sole original advanced to algorithm_primitives.hpp24:13
invalid operands ==,rc1 2.464607536s no object/link/target; cumulative
lexer remains incomplete. No whole analyzer/formatter/Native generation.


### CP71: bounded ordinary internal DispatchResult by-value, selected scalar trait

Actual genuine selected two-TU ordinary prerequisite12 actions, provider
compile1.502227095s6632B and consumer1.038580008s4792B, four actual
ELF/machine inspectors rc0, physical layout24/8,16/8,16/8, lowered
sret3/4, actual internal link .335336043s3obj28reloc8192B target42
.007669618s. Strict provider/temporary-escape/inactive-read rc1
.272872126/.292580790/.265396953s; wrong-payload rc1 .301611877s.
No external SysV RAX echo proof; bounded internal Course ordinary
only, no generic ABI/Strict/general expected result admission.

Actual selected is_scalar direct7/7 installed3/3,28 assertions and
SFINAE/requires paths, three true negatives plus Strict rc1.
Coherent selected header-only update6605B, no new compiler/link action,
same compiler inode/36567296B and three stamps; actual selected install
.722452644s/37269396B. One actual original main crossed scalar to
selected native_vector.hpp24:5 alignof(T) size of incomplete class,
rc1 3.984037898s one complete zero omitted, no concrete T in diagnostic,
no object/link/target.

Original unchanged effect-summary ordinary38456B/2.623429041s,
20 runtime-only undefined and one strong export, no retained unit/link/
target, separate pending2. Actual corrected original simple_quoted_runs
ordinary46584B/2.197035178s, one project gpu_backend_built import,
separate pending3 source/observer/doc, no API link/target.
Actual lexer local macro membership boundary passed and original now
accepted115136B/2.285297582s,56 input dependencies, strong lex_cpp
FUNC GLOBAL size7829 (matches earlier true retained layout import);
28 physical imports including diagnostic project owner, no link/target
or Strict/full formatter. Cumulative actual lexer source/observers/docs
now compile-accepted/API-pending separate, prior layout retained.
No full Native generation or old EH/cxrt replay.


### CP72: actual typed return observation, incomplete vector owner guard split

Actual coherent6 differing paths, initial actual maintenance rc2
13.683985841s2 CXX/0 LINK incomplete ClassTemplateFacts at 108/156/299.
Exact defining-header include native_typed_facts.cpp29137B, no semantic
change; retained affected resume1 CXX+link7.895294789s/36614056B,
three stamps unchanged; matching SDK .671083038s/37324682B.
Actual new typed observation4 actions provider compile .837416809s
/ELF .013555733s obj6648B three selected return rows; consumer
.452473624s/ELF .009461312s obj4800B four actual caller rows.
All six indirect signature rows pass1 alias2 ptr8 object24 void/exclusive,
three physical definitions/three declarations, actual caller destination
origins and relocs2+1+1, physical result24/8 and two 16/8. Both whole
LowIR incomplete; prior ordinary CP71 target and negative proofs
retained, no new link/target or external ABI/Strict admission.

Actual vector owner guard split direct11/11 including exact77 source
guards, selected installed3/3, actual incomplete shape-only contract,
complete-owner lifetime5/5/10/20/live0 and8 matched maps/releases1210B,
target42. Actual original main crossed incomplete vector alignof to
selected type_traits27:73 Native parenthesized aggregate requires 1 to
64 flat arithmetic fields (linked_container.hpp10/forward_list.hpp8/
json.hpp173), rc1 3.837274625s/no object/link/target. No blanket
constructible/aggregate claim.

Actual retained effect-summary API3/3 prior real38456B provider,
new consumer2.787185535s149336B/87IDs318237B, internal link
1.387931125s18obj2572reloc78208B target0 .049442675s,
8 matched maps/releases9442B, actual71 instruction records70 distinct
placed, eight counts/atomic controls, no provider replay or decoder/full
analyzer claim. Actual retained4 quoted API3/3, consumer2.318692551s
89400B/51IDs166159B, link1.536869324s14obj3235 applied relocs82032B,
target42 .085366327s17 groups/64 growth,49 matched maps6218B, no
provider replay. Exact bounded source/fixtures/observers only;
prior broader lexical tasks not generalized.

Actual unchanged formatter core source17220B first original ordinary
rc1 2.578650857s cxfmt.cpp13:2 missing <cctype>, no object/link/target.
Separate observer/doc refusal; prior lexer/layout accepted compile-only
remain pending. No old replay, full Native generation or later gate.


### CP73: exact constructor-body and aggregate trait diagnostics

Actual coherent12/12 differing,8 CXX+link11.360423497s/36627320B,
three stamps unchanged; selected SDK .693266821s/37337946B.
Actual constructor observation provider typed compile .514527659s
obj3168B, three bodyVerified rows; wrong tag .278767589s1184B
row false tag-value, extra body .287636393s1192B row false
constructor-shape, both retain prior Return identities without body IDs.
No link/target, no semantic/ABI/runtime admission, prior actual ordinary
return retained.

Actual aggregate trait context6/6: genuine existing flat control
compile .124312564s/link .172607353s/target42 .016446795s;
65 bound/empty trait/ordinary empty each rc1 .106740126/.102709564/
.102463859s. Actual original main rc1 4.350029450s same diagnostic
type_traits27:73 with precise context note: target
nlohmann::detail::identity_tag<std::initializer_list<nlohmann::detail::
json_ref<nlohmann::basic_json<...>>>>, struct, memberCount0,
argumentCount1, unsupportedShape=zero-members, requested/expression
std::basic_string<char,...>, xvalue. Actual complete two diagnostics,
no object/link/target, no constructibility semantics changed.

Actual narrow formatter ASCII extension helper3/3: exact source
boundary17220→16497B, compile2.168134591s40960B52 inputs, link
1.088318284s10obj1395reloc36976B, target42 .019997642s, zero allocation,
all256/26 folds/40 cases/7 unknown. Actual original core advanced
to missing <sstream> line15:2 rc1 2.597762724s, no object/link/target;
verified bounded classifier/substitution only, not fmt-core product.

Original atomic-order actual ordinary34456B2.610784627s/79 IDs316122B
26 runtime-only UND and strong collect_lowir_atomic_order_facts,
separate compile-accepted/API-pending2. No unit/Strict/HB claim.
Actual original IdentifierRunLookup rc1 2.375523300s source42:15
std::move undeclared, no object/link/target, separate refusal2.
Prior lexer/layout compile-only remain pending. No full Native generation.


### CP74: guarded caller observation, narrow empty aggregate trait, retained atomic API

Actual 11 coherent differing paths,2 CXX+link10.704884041s/36655304B,
three stamps unchanged; selected SDK .627016694s/37365930B. Actual
caller observation ordinary compile .448702813s2112B four verified
destination rows104/111/112/115, shared class105/tag106/storage107/
bool108, value getter109/active110 read1+1, error getter113/active114
leaves29/30 read2+2, no boolean reference conversion. Unguarded
.279811945s1064B guard-shape false and wrong-guard .282059470s1328B
active-access false, both actual compile-only rows retained with no
active IDs. No old target/link, no ABI/semantic admission.

Actual narrow zero-member trait7/7, tag compile1.170279505s/link
1.080382601s/target42 .013516458s, 16 static assertions and dependent
overload. 65-field/ordinary-empty/base/union genuine hard refusals
.264110299/.249377492/.256179115/.263694356s. One actual original
main crossed zero-member identity tag to json.hpp21173:14
std::is_nothrow_move_constructible<value_t> undeclared nested-name
rc1 4.007747025s, no object/link/target. Scope exact trait only,
ordinary controls unchanged, no broad aggregate proof.

Actual retained atomic-order original unit3/3, consumer2.983733464s
97584B/82IDs320212B with retained original provider34456B; internal
link1.277750914s18obj2197reloc65920B target0 .066433531s,
7 exact maps/releases2545B. Existing assertions empty/three nonatomic/
eleven storage/nine facts and six order values all pass. No provider
replay or synchronization/HB/full analyzer/Strict proof.

Actual bounded counted diff first source boundary passed, actual compile
rc1 emplace_back absent; exact push_back correction, current direct3/3
compile2.204479501s59528B53 inputs/internal1.080917659s10obj1487reloc
41072B target42 .098753064s, eight diffs452B/max decimal,44 matched
maps/releases5518B. Actual original core crossed sstream to move undeclared
source66:13,2.557117276s rc1 no object/link/target. Verified bounded
source substitution not fmt-core whole acceptance. Actual corrected
IdentifierRunLookup ordinary32912B2.663945341s, two strong ctor/find
exports runtime-only imports, separate compile accepted/API pending3.
No full Native generation or cxrt replay.


### CP75: shared source-only expected enrollment, nothrow move and lookup closure

Actual coherent9/9 differing,7 CXX+link24.582691998s compiler36712720B,
three stamps unchanged; SDK .697421233s/37423777B shared52/vector4.
Actual shared pointer identity source enrollment8 actions:
Strict provider2.452075769s rc1 source rows/enroll3/3 error2/value1
pending3; consumer .261617192s rc1 rows/enroll4/4 reads6 pending4.
Actual wrong-tag/extra-body/unguarded/wrong-guard rc1
.270433757/.238953165/.270517840/.252617362s, each observed1 but
enroll0/pending0. All prior findings remain; no objects/LowIR/machine/
physical/ABI validation. Affected ordinary typed adapter provider
.276371689s3168B and consumer .326099923s2112B compile rc0 only.
This is shared source identity enrollment, not lifetime/physical/ABI
or general expected Strict runtime admission. No old link/target replay.

Actual selected nothrow move direct6/6 and installed3/3,30 assertions
and true 1 move/1 assign/3 destruct identities, two exact map/releases
160B, targets42. Contradictory ctor/assign and Strict refuse. Matching
installed compile2.108986707/link1.520502612/target42 .033455136s.
One original main crossed vendor trait to own cps_model_cli.hpp11:9
no viable function call, rc1 4.170067998s no object/link/target.

Actual retained IdentifierRunLookup API real consumer74816B
2.478220010s; first observer omitted const find mangling prefix and
stopped before link, exact observer-only correction, retained same
provider32912B/consumer. Actual resume internal link1.354148303s
image53360B11obj2137 checked/2001 applied950 TLS/7 archive, target42
.130984493s17 groups64 growth,80 exact matched maps/releases9119B,
ctor6 physical relocs and find10 typed direct/relocs. Resume actual2/2
wall1.947481570s, no recompile/provider replay or full lexical admission.

Original EH marker ordinary51576B6.398321507s,79 IDs316357B,26
runtime-only UND and strong collect_lowir_eh_regions, separate pending2,
no unit/link/Strict. Actual formatter direct utility source dependency
boundary passed, current original core15066B rc1 2.664338610s source100:9
counted view append no viable function. Exact bounded include dependency
verified, not original product acceptance. No full Native generation.


### CP76: bounded retained EH and CPS borrow, ordinary projection still incomplete

Actual coherent10/10 differing,72 CXX+link50.303865245s compiler
36731128B, three stamps unchanged; matching SDK .654037352s/37442185B.
Actual ordinary projection provider .753261870s6632B and consumer
.470148640s4792B compile accepted, consumer plan/read0/0 instead of
expected1/6; four exact previously verified typed rows and six reads
remain, LowIR95/MIR94/328B14 fixups observed. No physical plan,
ELF/machine/link/target/no-plan controls. Separate incomplete10
source and explicit incomplete physical compiler/SDK. Actual isolated
host diagnostic compile2.539608138s/link31.237619084s; graph rc3
parse .043949554s due hosted parser/dialect option mismatch, no graph
or semantic result. Both first raw attempts retained, no repeat.

Independent actual retained EH unit first existing fixture parse EOF
rc1 2.853107468s; exact missing namespace closing brace only correction
and same retained original provider51576B. Actual corrected consumer
2.553012333s137456B/82IDs321170B; link1.196246033s18obj2695reloc82304B
target0 .045039043s,14 matched maps/releases9685B, actual67 storage
records66 distinct placed/four marker rows/six kinds with location/
cycle/invalid/unplaced controls. Bounded API verified, no provider
replay or full EH semantics/Strict.

Actual explicit CPS live-owner borrow boundary/direct6/6, actual
original main rc1 4.223987096s advanced to cps_model_cli.hpp47:22
component.starts_with(':') no member. No object/link/target.
Actual formatter counted apply_edits boundary source15142B, original
core crossed counted append to std::overflow_error undeclared at120:19,
rc1 2.745756683s no object/link/target; bounded source boundary only.
Actual original identifier CPU wrapper31B/real .cu5835B compile
45168B2.353718530s,50 inputs169154B/493 probes,132 EH TLS, only runtime
imports and routed/CPU strong exports, no CUDA imports/actual GPU.
Separate compile-accepted/API-pending2. No full Native generation.


### CP77: selected overflow class and char starts; incomplete projection reason

Actual coherent21/21 differing paths,73 CXX+link68.488774321s compiler
36777088B/stamps3 unchanged; matching SDK .653557550s/37493511B,
stdexcept archive44952B one member. Physical producer explicitly
contains prior incomplete projection; no promotion.

Actual selected overflow_error provider41488B1.222969417s, actual two
consumer/thrower TUs and direct internal target42,18 matched maps/releases
1310B. Exact actual provider-based archive validator8/8: unselected
default rc0 .047526795s; six focused malformed names/base/what/callable
target/extent rc2 .164304432/.168106540/.180760846/.180051797/
.162304761/.175975416s; restored rc0 .194863015s, original unchanged,
wall1.421928173s. Actual installed runtime4/4 thrower1.666648032s
17624B/consumer1.755461514s38712B/link1.171002827s14obj2431reloc
57496B selected stdexcept1/1, target42 .030961596s,18 matched maps/
releases. One original fmt-core crossed overflow_error to source133:5
no viable assignment operator,2.632042864s rc1 no object/link/target.

Actual selected char starts_with direct6/6 installed3/3 compile
2.123101080/link1.576099920/target42 .037556455s, one exact map/release
56B and 256-byte cases, C-string/view unsupported and Strict refusals.
One actual original main crossed starts_with to selected native_optional
.hpp39:5 static assertion and exact instantiation std::optional<
cx::NativeCxcIdentity>,4.063805915s rc1 no object/link/target.

Actual projection diagnostic consumer-only .755004967s4800B compile
rc0, plans0/reads0, attempt1 reason7 OwnerLayout, rows4 verified4,
first row1 layout present/complete1 state0 NotStarted/known0, extent
and alignment0. Six status0 reads and lifetime unsupported6,
whole complete=false preserved. No provider/link/target/replay.
Prior CP76 projection10 and current diagnostic additions remain
explicitly incomplete cumulative12, no runtime or full generation.

Original actual block_schedule rc1 2.692839420s source37:78 std::max
undeclared, separate refusal2, no object/link/target. Original comment
CPU wrapper42B/actual .cu8862B ordinary63440B2.304126316s,
53 IDs178861B/490 probes,162 EH TLS, genuine routed and CPU strong
exports, no CUDA deps or imports; separate compile-accepted/API
pending2, no link/target. No new GPU or Strict proof.


### CP78: actual retained identifier producer/lookup; projection lifetime still pending

Real retained two providers (original CPU wrapper and lookup) with new
76384B consumer, actual compile2.215865430s. First observer refused a
changed selected header extent; exact observed non-demand continuation
only, actual missing internal link1.273184826s/12 objects/2009 applied
relocations/918 TLS/53360B, target42 .064737095s, 12 groups/64 generated
ordered runs and 20 matched maps/releases4927B. No provider or consumer
replay; bounded API only. Actual corrected block_schedule original
ordinary106856B/2.859533526s, 85 IDs350564B, 34 runtime-only undefined,
remains compile-accepted/API-pending, not linked or executed.

Matching actual CP78 maintenance producer 72 CXX+link52.678657809s,
36791152B, SDK37507575B is explicitly incomplete projection candidate.
Actual required owner layout request/success1/1, plan1/read6 observed,
provider plan0, consumer3504B/LowIR76/MIR66/code222. First actual gate
refused advisory stack lifetime unsupported unknown/derived address6/6;
no physical readelf validation, internal link, target or no-plan controls
executed. Cumulative CP76–78 source and physical candidate separate;
no verified projection promotion, general ABI/lifetime, or Strict claim.
No successful whole Native generation.


### CP79: bounded ordinary expected guarded projection and retained APIs

Actual CP76–79 cumulative narrow projection completed as ordinary Native,
not Strict or external ABI admission. Matching build7/7 changed,
9 CXX+link11.224297564s, compiler36817528B; SDK37534494B .667907838s.
New host compile/link1.365865636s, target0 .016592097s, six fixed-frame
reads, 17 mutation refusals and unchanged dynamic epoch finding. Actual
provider .730097605s6632B plan/read/request/success0 and consumer
.435251581s3504B plan/read1/6 request/success1/1. Six independent fixed
local ranges slots0,1,2,2,3,3, widths8,8,1,8,1,8 and offsets0,0,0,8,0,8;
depths2,2,3,3,3,3; dynamic stack unsupported0 only for this genuine
local-frame projection. Local initialization unsupported, unknown
reads/writes8/8, both wholeComplete=false. Eight actual main calls and
physical frame offsets24/48/72/96; readelf/objdump actual. Internal
link .318738155s3 objects22 relocations8192B, target42 .006499950s.
Two genuine no-plan controls ordinary compile-only .256337361s1064B and
.294749287s1328B, all four counters0. Preserve CP76–78 failed raw;
no generic lifetime, external SysV, broad ABI, or Strict/full admission.

Retained actual block schedule unit3/3 with original CP78 provider,
consumer166416B,18 objects3284 relocations94592B, target0,87 matched
maps/releases9512B. Retained comment/state two real providers, actual
consumer82056B4.550241893s; first physical shared weak observer refusal
then precise immutable literal-target equality, resume missing2/2
1.373477444s12 objects2331 applied1041 TLS61552B, target42 .150148369s,
16 groups65 queries and47 matched maps/releases8856B, no replay.
Only those bounded APIs (not whole lexical pipeline or analyzer).
No successful whole Native generations.


### CP80: source-only provider prerequisites and bounded retained hints

One actual matching maintenance build6 exact differences,3 CXX+link
19.669332520s,3 unchanged stamps,compiler36864496B and selected SDK
37581462B .720026309s. Actual provider metadata .596350574s3168B
three source rows verified; selected inner field122/parameter123/copy118,
destructors119/120/121/124, actual two error rows inner init1/dtor4,
value inner0/dtor3. Structural extra statement .305415909s2248B
provider-lexical-body; wrong source .303163904s2384B provider-parameter.
Both actual compile-only false controls preserved constructor identity
and refused provider proof. No link/target/codegen, lifetime/ABI or
Strict admission, no old target replay.

Actual retained11 hints API3/3 first6.946107352s, real retained668880B,
15 project edges,3052 provider weak comparisons3047 exact+5 actual
local literal equivalent, new consumer499 exact, actual consumer54960B
2.167160971s/50 IDs170954B, link21obj4760 applied/1994TLS122992B
2.234826561s, target42 .309419622s19 groups64 each/256 whitespace,
141 matched maps/releases32023B. Scope actual CPU classify and hints
only; no full lexer/GPU or provider replay. Original branch_facts
compile-only3.703791630s47168B86 IDs348986B,28 runtime-only undefined;
separate pending2, no API/link/target. No whole Native generation.


### CP81: actual ordinary fieldwise provider and field-context observation

One matching maintenance compiler16/16 changes,73 CXX+link54.945678100s,
36888592B, three unchanged stamps; selected SDK37605558B .712926341s.
Actual ordinary provider1.397721404s2944B, plan/returns/stores1/3/8,
wholeComplete=false. Exact real scalar stores, input identities, no
padding/call/SIMD in scoped provider, actual ELF .102786222s and
machine .023929243s. Matching consumer .559872411s3512B real projection
plan/read1/6 and layout request/success1/1; provider plan0 on consumer.
Actual internal link .376238978s3obj14reloc8192B, target42 .012410269s.
Two actual no-plan controls .307335499s2248B and .640244345s2384B,
all provider counters0, ordinary compile only. No external ABI,
general lifetime/initialization, lexical scope or Strict admission.

Actual four field-trait diagnostic refusals, then one original CX
main4.644806831s rc1 exact cx::rt::pair<const std::basic_string<char,...>,
nlohmann::basic_json<...>> field first ordinal0 nonfundamental public
nonoverlapping/nonpacked const string, one xvalue string arg, layout
not done. No semantic weakening or object. Actual retained branch
facts original provider and true unit3/3 consumer182968B/18obj3191
reloc90496B/target0,21 matched maps5075B. Original SourceBuffer3998B
rc1 2.716070294s source_buffer.cpp5:2 missing istream, separate refusal.
No whole Native generation.


### CP82: ordinary same-Program full-LTO existing route and selected pair

Actual existing full-LTO grouped provider+consumer on immutable CP81
.043819327s combined1704B,5 functions/106 LowIR/77 MIR/269 codeB,
provider1/3/8 and caller1/6/layout1/1. Actual four same-object PLT32
calls offsets66/98/c6/f7 hex, provider symbols17/17/13B and main212B,
six physical scalar reads. Actual ELF .008853455s and disassembly
.013385374s, internal link .258931680s2 objects14reloc8192B, target42
.006227635s. Genuine multiple-source compile facts refusal .011800704s
rc1 no artifact. All6 actual actions, no compiler change or unsafe
admission, no separate provider/consumer replay.

Selected nonaggregate pair direct8/8; exact header-only refresh one
difference, actual maintenance Make0 CXX and one relink6.207895384s
same compiler extent36888592B (three stamps unchanged), install
.654363025s/37606667B. Matching installed actual3/3. No full Native
generation. SourceBuffer clean input role migration13 explicitly pending:
actual memory original39064B2.252820398s, 53 inputs177071B/524 probes,
sole project import TranslationReader::spliced_new_line; memory compile
only, file/pipe/whole input closure unverified, not in physical producer.
Original local_alias_pairs ordinary47472B2.640353099s83 IDs332162B,
28 runtime-only undefined, no API/link/target. Separate pending2.


### CP83: selected array size and retained local alias pairs API

Exact selected header-only change1, actual maintenance Make0 CXX/1
relink7.323595041s same compiler extent36888592B/unchanged stamps3.
Fresh selected SDK37606921B .764017608s. Actual fixed array size
direct7/7 and installed3/3 compile2.754962187s/link1.555103910s/
target42 .032820049s, genuine source descriptor observed, no allocation
or generic range trait/Strict claim. Actual original CX main
4.177357703s rc1 crossed prior std::size to native_runtime_obligation.hpp
62:16 ambiguous overloaded comparison, one complete semantic diagnostic,
no output.

Actual retained local alias pairs API3/3, existing CP82 provider47472B,
consumer110920B/18 objects2497 relocations74112B, target0,23 matched
maps/releases2061B. Only bounded advisory API, no whole analyzer or
general alias/lifetime admission. Source input migration13 remains
pending; new actual consumer52288B1.744234317s accepted, first stale
stdexcept D19 count corrected to20 actual; observer new utility_core
pair addition2156B vs1047B stopped before link/target. Separate
retained consumer2 and both raw attempts, no consumer/provider replay.
No Program report change this checkpoint. No full Native generation.


### CP84: incomplete Program report, retained link and original frontiers

Actual matching maintenance candidate9/9 exact changed,75 CXX+link
64.503556318s compiler36939768B, three unchanged stamps, SDK37658097B
.695075394s. Candidate explicitly INCOMPLETE: actual first group
.003482224s rc1 unsupported driver option --emit-program-facts, no
object/report/physical or three preflight controls. Outer driver
allowlist missing new option; no workaround, replay or admission.
Prior ordinary actual same-Program target42 remains bounded and distinct.

Actual retained SourceBuffer memory consumer link1.522744531s image
53360B with validated inputs/image, actual stdexcept1/1; observer
incorrectly required symbols in intentionally sectionless final image.
No target executed; preserve both actual raw resume attempts and prior
pending input migration13/consumer2. Exact resume2 remains pending.
Actual original pointer_origins rc1 2.613008391s source61:43–54 missing
emplace_back, no object/link/target/solver. Actual original formatter
core ordinary accepted190912B but no retained real link, target or
whole formatter. All product scopes separate pending; verified global
documentation only this checkpoint. No whole Native generation.


### CP85: actual ordered Program report and selected enum swap

Actual CP84 Program9 plus exact route4 dedup11 and selected headers2,
13 physical paths,6 differing,2 CXX+link10.045764432s compiler36939768B,
three unchanged stamps. Matching SDK37658522B .683703186s. Actual new
ordered two-source report .929269349s140164B/ELF4600B, source units0/1,
three provider definitions symbols1/2/3, parameterSlot0/sourceTemp2
and signatures0/1/2 resultPass1 alias2 pointer8 object24 void,
exclusive. Eight scalar stores actual offsets/widths0/1,8/8,16/1 twice
and0/8,16/1, depths3/3/1 twice and2/1. Six fixed reads actual caller4,
callee3/3/1/1/2/2 slots0/1/2/2/3/3 and call IDs1/15/29/50.
Five functions eight nonrecursive calls, complete=false,
optimizationChanged=false. Physical readelf .045823215s. Five actual
preflight controls O1 rc1 .010771568s, path conflict rc1 .029949077s,
single compile facts rc1 .010686033s, interpret rc2 .002939035s,
primary AST rc2 .002602494s. No link/target or Strict/ABI admission.

Actual CPU enum direct8/8 and matching installed3/3. Real vendor
fixture crossed scalar swap to union swap at json.hpp21185:9,
4.636939196s rc1, no object/link/target/Strict/main. Actual retained
SourceBuffer memory target-only42 .056317168s same verified53360B
image, all16 groups/26 mappings and releases2885B, no repeat. Bounded
memory role proof separate from pending whole production migration13
because old callers require removed ReadFrom; no automatic source
promotion or legacy shim. Pointer-origins causal seed emplace crossed,
next pair comparator functional_core.hpp12:16–19 rc1 2.603527876s no
obj/link/target. Separate exact3 incomplete, no solver or GPU.
No whole Native generation.


### CP86: actual normal-completion provider writes observation

New exact host unit compile/link2.877500653s image1305440B, target0
.022708900s, actual stdout two positive shapes and 14 mutation refusals
PASS. Seven exact source/test/doc changes, matching 7 CXX+link
21.303145233s compiler36957904B stamps3 unchanged; SDK37676658B
.680597569s. One new group metadata compile .902211435s combined
4584B report140445B, actual three provider rows symbol1/2/3 slot0
sourceTemp2 sig0/1/2 indirect exclusive ptr8 object24 void. Actual
eight scalar stores unchanged; normalCompletion observed true and
failure null all: return10/coveredInstructions11/coveredUses10/regions3
twice, value return7/instructions8/uses7/regions2. This is normal
completion write observation only: no caller initialization or general
lifetime/Strict/ABI; no new physical/link/target or old preflight replay.

Actual source_input original35736B7.082395098s on immutable CP85,
53 inputs175093B, genuine six selected FILE functions and no project
UND; file/pipe/actual API/caller migration13 still unverified, provider
compile-only2 separate. Corrected original pointer_origins
197312B2.522505165s86 IDs361548B,35 UND and solve_flow project import,
strong T; exact3 compile-only pending actual solver/API. No full solver,
whole analyzer, GPU or Native generation.


### CP87: actual tag-read observation and selected union swap

Exact host tag accessor/owner call unit compile/link3.294553800s
image1318384B, target0 .022336749s, actual two positives plus14
mutations refused. Matching10/10 changed,10 CXX+link23.468008678s,
compiler37000392B unchanged stamps3; SDK37719993B .714465161s.
Actual one new group .938493920s ELF4592B/report141359B. Selected
symbol5 observed true failure null, load3 return4 instructions5/uses4;
exact owner slots0/1/2/3 calls3/17/31/52 expected truth1/1/0/0.
No generic effect rewrite, caller initialization/lifetime, full report
admission or Strict/ABI; no old group target/physical/preflight replay.

Selected union swap direct12/12 and matching installed3/3;
real vendor descriptor compile crossed union swap21185 to
json_pointer::split reference_string.find_first_of('/',1) at
json.hpp15158:33–48 rc1 5.355680408s, no object/link/target/main.
Actual retained SourceInput API8/8 wall4.268143700s, consumer36224B,
link1.232776370s17obj2073 applied945TLS61792B, six target42; three
real positive65540B each, regular seek reserve65637B vs pipe196744B,
required-regular pipe/write-only/null genuine errors,18 balanced
maps/releases328856B. Bounded SourceInput proof separate from actual
production callers and migration, no full integration admission.
Original unchanged stages.cpp47784B1.678023155s/50 IDs171605B, real
solve_flow export and flow_cpu/classify_cpu imports, compile-only,
no solver or target. Actual formatter JSON layout accepted118120B
but no retained API/current full product. No Native generation.


### CP88: actual guarded-edge observations and selected char search

Actual host compile/link4.056486994s image1330224B target0 .023922750s,
two positives and eleven mutation refusals PASS. Matching6/6 changed,
1 CXX+link7.711767461s compiler37018440B stamps3 unchanged, SDK
37738310B .631117764s. Actual one new metadata group .908643735s
combined4600B/report142234B, six observed rows failure null, CFG
19 blocks24 edges. Four slot bindings0/1/2/3 branches5/19/32/53,
compares4/18/null/null, from0/4/8/13 continuation3/7/12/17, read
blocks3/7/12/11/17/16. Prior tag and owner calls unchanged. No
initialization transfer, generic safety/ABI/Strict or target replay.

Selected owned-char find_first_of direct cumulative5/5 actual with
observer-only correction and missing Strict only, matching installed3/3.
Real vendor descriptor crossed to std::add_pointer<ReferenceType>::type
json.hpp21473:56–66 rc1 4.806403616s, no obj/link/target/main.
Actual migrated SourceFiles source_files.h160:5–27 missing forward
declaration NativeTuDependencyFacts rc1 2.704054835s no object.
Source input and memory bounded prior proof separate, production callers
pending. Actual matching stages_cpu ordinary116688B1.773339991s
49 IDs171737B, strong classify_cpu/flow_cpu and sole project valid_graph.
Three actual CP85 retained objects now named, no solver/target yet.
No complete Native generation.


### CP89: actual caller memory closure report and retained pointer-origins API

Actual host caller-memory1 positive+15 mutation refusals PASS,
compile/link4.037230703s image1438904B target0 .024522950s. Matching
6/6 changed,1 CXX+link8.244950229s compiler37039192B stamps3 unchanged,
SDK37759346B .665215008s. Actual single new metadata group .890266843s
ELF4600B/report142367B. Scoped callerMemory observed true, failure null,
four owners, eight calls, six reads,30 pointer temporaries,14 address
roots and16 indices, generic initialization unsupported and mayUnwind4
unchanged. No initialized region, general effect/ABI/Strict admission,
no prior group target/physical/preflight replay.

Actual same CP85 retained pointer-origins/stages/stages_cpu three
objects genuine API3/3 consumer154984B,20obj4681reloc131456B target0,
70 balanced maps/releases7147B. Corrected CP86 product source and
CP86/87/88 provider observations now verified for bounded API, not
general pointer safety or solver/product coverage. Prior CP84/85
refusals retained separately. Selected add_pointer direct6/6 and
installed3/3 actual. Vendor descriptor crossed add_pointer to
json.hpp20498:21 no viable call5.004254780s rc1 no output/target/main.
Migrated SourceFiles direct forward declaration crossed to
source_files.cpp5:2 missing sys/stat.h,2.731577786s rc1 no object.
Exact3 remains pending and source migration separate. No Native generation.


### CP90: actual bounded normal-region association and selected range move

Actual synthetic host association1 positive+18 mutations refused,
compile/link1.582008449s image35792B target0 .015222202s. Matching
11/11 actual differing,1 CXX+link8.379425742s compiler37055672B stamp3
unchanged; SDK37776420B .670347088s. Actual metadata group
.879315056s ELF4600B/report144439B, observed true failure null,
4 owners/10 write ranges/4 tags/6 exact reads; slots0/1/2/3
providers3/3/1/2, provider calls1/15/29/50 tag calls3/17/31/52,
returns7/7/10/10 bits1/1/0/0 guards5/19/32/53,
continuations3/7/12/17. Provider stores4/4/6/7/6/7 to actual caller
reads9/23/37/44/58/65, blocks3/7/12/11/17/16, widths8/8/1/8/1/8
offsets0/0/0/8/0/8. Whole complete=false, generic init/mayUnwind
unchanged; association only, no transfer, target, external ABI or Strict.

Selected range move direct6/6 and installed3/3 actual. One true vendor
fixture crossed range move to json.hpp3109:15 no member,
5.314294960s rc1 no object/link/target/main. Actual Native path identity
direct3/3 wall2.879551878s obj31640B/image41088B target42;17 real
newfstatat, six physical device/inode pairs96B and18 balanced maps1008B.
Bounded direct proof separately from migrated SourceFiles production:
one actual updated original crossed sys/stat to source90:26–42
no viable string-to-view dependency content3.347338288s rc1 no object.
First observer preflight preserved; no integration admission.
Actual unchanged pointer_derefs rc1 2.585036472s source66:5–7
std::sort undeclared no object/link/target/solver. No whole generation.


### CP91: actual bounded lexical-local source observations

Actual matching7/7 changed,10 CXX+link24.650532124s compiler37078104B,
three unchanged stamps, SDK37798852B .661880169s. One actual group
.883582115s ELF4584B/report146026B. Four owner rows caller4 callee3/3/1/2,
slots/ordinals0/1/2/3, actual source4:16,6:16,8:16,11:16,
sourceIdentity true, three existing destructor checks each all
symbols null (no materialized destructor). Actual start/end blocks
0/4/8/13, startAfter null, last1/15/29/50, cleanupFirst/before/after
all0, fullExpressionRegion/inert/destroyed/returnedLocal/staticOrReference
false. Two genuine no-plan grouped compile-only controls rc0 observed0:
unguarded .528065494s ELF4248/report80120; wrong guard .521259623s
ELF4792/report95008. No initialization/effect/lifetime/ABI/Strict or
forced destructor admission, no host or target/replay.

Actual counted SourceFiles source original crossed raw view to
source_files.cpp92:12–23 emplace_back missing3.617021346s rc1 no
object/link/target; exact4 incomplete incl unrun content fixture.
Actual corrected pointer_derefs source4385B ordinary65576B
2.668219723s87 IDs360924B,22 runtime-only undefined strong export;
exact3 compile-only pending real API, no solver/link/target. Actual
contract formatter original11780B ordinary91072B accepted but no
full API/link or target. Replace deferred entirely; no Native generation.


### CP92: actual owned string replace and bounded retained deref API

Two exact selected SDK header changes, actual maintenance Make0 CXX/
1 relink5.927957220s same compiler extent37078104B stamps3 unchanged;
SDK37801289B .682892620s. Actual selected replace direct7/7 including
genuine bounded RLIMIT_AS failure typed bad_alloc transaction target42,
old4194305B preserved, invalid-position SIGILL no map/core file, genuine
negative and Strict refusal. Matching installed3/3 compile2.206374816s,
link1.563375346s,target42 .068706314s. Actual vendor descriptor crossed
replace to json.hpp9483:53 no member4.506182679s rc1 no output/target/main.

Actual retained corrected deref provider and new unit3/3,
consumer171816B,18obj2970reloc90496B, target0,32 matched maps35337B.
Exact CP91 source and observer/doc+CP92 fixture/runner/doc verified
bounded API only, prior CP90 refusal separate; no broad pointer safety,
solver or Strict admission. Actual SourceFiles original6360B
3.942999500s ordinary accepted ELF203216B,85 deps316489B/942 probes,
616 typed calls/588TLS, real source/content dependency raw2/2 each,
remaining actual project NativeTuDependencyFacts input/content; full
production caller/dependency integration pending, actual fixture
unrun. Exact4 separate. Lane1 deferred entirely. No Native generation.


### CP93: actual selected rvalue vector emplace and guard frontier

Exact one selected vector header changed, actual maintenance Make
0 CXX/1 relink6.895593619s same compiler extent37078104B, stamps3
unchanged; SDK37801724B .713558892s. Actual direct10/10 finite same
rvalue vector emplace, 78 exact guard inventory including existing
incomplete-vector count adjustment only, seven actual returned
slots/owner operations and lifetime counts2/5/7/0, six negatives and
Strict refusal. Matching installed3/3 compile2.716934593s,
link1.634103464s,target42 .047212829s. Genuine vendor fixture crossed
prior missing emplace to selected native_vector.hpp102:13 static
assertion,5.567152572s rc1 no object/link/target/main. No generic
vector, JSON or Strict admission.

Actual original tu_dependency_facts unchanged5257B using retained
CP91 rc1 missing ostream5:2,35.968554394s (host delay), no output;
source integration pending separate. Actual unchanged memory_access_ranges
3655B ordinary45488B7.513675372s82 IDs330726B,28 runtime-only UND
strong export; compile-only pending real API. Actual initializer layout
width source boundary crossed prior max to next no viable call, no
object. Lane1 deferred entirely, no new Strict source rule.
No successful whole Native generation.


### CP94: actual bounded memory-range API and stopped combined build

Actual retained CP93 memory_access_ranges provider45488B, genuine
existing test consumer146528B2.770758237s/85 IDs338012B,81 shared
identity inputs equal, sole named project import, internal link
1.221594455s18obj2889reloc90496B, target0 .072360706s,33 matched
maps/releases4927B zero residue. Actual3/3 bounded API, no broad
solver/Strict/GPU or whole analyzer.

Exact combined lane1 provider-rule7 plus lane3 source-role9 dedup15,
actual 15/15 overlay; Make rc2 8.981487643s ZERO CXX/LINK because
canonical frontend_source_sets requires missing configured source_input.o.
Prior compiler37078104B/stamps3 unchanged and existing CP93 SDK only,
no new installed candidate or actual Strict source-rule/negative gates.
All source changes explicitly incomplete, lane1 exact saved toolchain
400614B independent from combined400761B, no product promotion or
fallback. Preserve actual failed build/cache and prior verified snapshot,
no retry. SourceFacts split actual core3358B on immutable CP91 crossed
ostream then pair comparison51:12–18 rc1 3.158683239s no object,
serializer/caller/fixture not executed. New rule and diagnostic lane5
not admitted, no full Native generation.


### CP95: independently coherent provider source-rule and diagnostic scopes

CP94 combined failed build preserved; restore exactly four actual CP93
configured source paths (source-set32750B, module batch8874B, TU facts
5257/1486B), not current canonical pending source migration. Selected
lane1 isolated toolchain400614B (canonical combined400761B unchanged),
seven rule paths and disjoint seven diagnostic paths; exact configured
18 paths, 13 differing, actual maintenance14 CXX/link1 in29.231846163s,
compiler37086856B, unchanged stamps3/3, matching selected SDK37810476B
in.678542947s. Unselected pending serializer not built, no combined
product assertion. Provider-only actual Strict source-rule three
fail-closed compiles: positive counters1/1/2, enrollment3/pending3,
rc1 .260086479s first remaining native_expected_primary.hpp17:1;
wrong-tag and extra-body controls0/0/0 rc1 .254010067/.366812348s,
native_unexpected.hpp11:1 remains. No output objects or full admission.
Actual member-template static-assert diagnostic6/6, one valid ELF1160B,
five genuine refusals, no semantic changes. Actual vendor causal
rc1 5.031871102s, same native_vector.hpp102:13 identity guard, now
observed owner T=basic_json<...> and function U=json_ref<same>,
no outputs, no broader conversion or main re-probe. Independent original
SourceFacts crossed pair inequality, next functional_core.hpp12 less
pair compare refusal; unchanged slot-overlap source std::sort missing;
both pending. No full Native generation or later gate.


### CP96: independent provider nonvoid primary source rule and bounded const wrapper range

Prior actual coherent CP95 source-set32750B retained, exact rule7
including independent toolchain400834B (two counter transfers only,
canonical combined400981B untouched), selected vector33040B. Actual
8/8 differing, maintenance6 CXX/link1 23.774825240s, compiler37091080B,
stamps3 unchanged, matching selected SDK37816826B .812320041s.
Provider actual source-only fail-closed rc1 1.433814152s, old counters
1/1/2, new1/2, enrolled3/pending3, first remaining void primary50:1.
Wrong-tag and extra-body actual rc1 .547721189/.311648346s, counters
all0 and no artifact. Independent actual selected vector const
foreign wrapper range direct11/11 and installed3/3, target42, exact
12 mappings/releases973B. Genuine original vendor crossed old copy_at
identity refusal, now actual instrumentation entity identity budget
exceeded rc1 5.153163134s, trace766406B; no object/typed/dependencies,
link/target/main. No budget change. Actual original SourceFacts
identity comparator accepted110928B3.374896187s, ABI and serializer/
caller/fixture unproved. Slot overlap original corrected ordinary
accepted53416B2.619177112s, bounded API still pending. Formatter
preprocessor local widths crossed max and actual source86 owner/view
comparison refusal. No combined product promotion, full Strict or
Native generation claim.


### CP97: provider unused void forward, genuine retained slot API, standalone descriptor product

Actual independent prior CP96 source-set32750B, exact12 rule paths
including actual isolated401068B (canonical combined401215B untouched).
Actual maintenance288 CXX/link1 due real flat_map/analyzer dependencies,
128.028600709s compiler37099992B, stamps3 unchanged; selected SDK
37825738B .985282907s. Four real Strict refusals: provider .293708153s
old1/1/2+1/2 void1/1 pending3 first cxrt.hpp24 alias; true void-demand
.569657184s same source rows void1/0 pending3 first primary50;
wrong-tag .343283567s and extra-body .261362032s all0/no enrollment
first unexpected11; all no objects or validation. No full admission.
Actual retained slot overlap CP96 provider53416B and CP97 consumer
79808B sole exact two imports, internal18obj2432reloc78208B target0,
28 paired maps25204B, 75 rows70 pairs existing+new assertions;
six scoped paths now proven. Actual standalone descriptor genuine
ordinary opt-in on immutable CP96 compile4.590338944s ELF395720B,
link2.113397313s17 objects4533reloc115088B, target42 .097239281s,
Strict refusal3.735351660s. 111 deps1373807B/2905 probes, typed
requested0/work0/no sidecar, 26 accepted64 rejected56 counted bytes,
53 paired mappings4359B, real missing-key catch. No full typed/product
JSON claim, standalone helper/test only. One actual original Strict
main prior exact flags rc1 4.300812682s crossed mixed comparison
to native_runtime_obligation.hpp86:53 zero-argument emplace, no
object/safety/link/target; obligation source pending. SourceFacts
serializer ordinary actual rc1 map.at missing, preprocessor formatter
boundary passed then original next no viable call. No full Native
generation or combined migration admission.


### CP98: independent declaration-only provider aliases and real set-stack controls

Actual independent prior CP97 source-set32750B, exact8 rule paths
including actual isolated401280B (canonical combined401427B untouched).
Actual8/8 differing, maintenance6 CXX/link1 24.672447579s compiler
37104704B, stamps3 unchanged; selected SDK37830450B 1.069643606s.
Five actual Strict rc1: provider .354849279s and duplicate .432010086s
aliases/prototypes2/2, void1/1, enrolled3/pending3 first provider.cpp3:1
declaration; duplicate extra refusal remains. Void-demand .370809625s
alias0/0 void1/0 pending3 first primary50; wrong-tag .275762177s and
extra-body .258988450s all0 first unexpected11. No objects/validation.
Actual isolated descriptor set-stack fixture on immutable CP97 ordinary
4/4 including actual full typed835 types1652 entities, ELF66480B,
63 inputs237740B/534 probes,10obj1599reloc41072B image target42,
30 paired maps2937B, real Strict refusal. Original Strict main causal
crossed zeroarg emplace to obligation.hpp104:12 ambiguous comparison
rc1 4.396327573s, no object/safety/link/target. Stage only actual
standalone tests/doc; production obligation remains pending.
Actual serializer original4531B compiled49176B3.233292586s, strong
write_json; actual preprocessor6416B compiled79032B2.556269829s strong
layout and retained lex_cpp import; no link/target, both API pending.
Actual init facts unchanged11103B refused88:5 zeroarg emplace,
4.649063430s no object. No full product, Strict or Native generation.


### CP99: provider identity assertion, bounded dependency report API and path-field controls

Actual independent prior CP98 source-set32750B, exact12 rule paths
including isolated actual401389B (canonical combined401536B untouched),
actual12/12 differing, maintenance167 CXX/link1 93.673161266s due
actual semantic_unit dependencies, compiler37119128B stamps3 unchanged;
SDK37844874B .685834521s. Seven actual refusals: provider .261032475s,
duplicate assertion .271976977s, duplicate alias .237099105s identity1
aliases/prototypes2/2 void1/1 pending3 first provider.cpp4:12 global.
Actual void demand .269575661s identity0 alias0 void1/0 pending3 first
primary50; wrong-tag .255714011s and extra-body .263322968s all0 first
unexpected11; contradictory .282469306s genuine semantic static assert
failed fixture3:1, no report or object. No full Strict admission.
Actual retained dependency core110928B and serializer49176B same
CP91 with genuine consumer71504B, link106872B target42, actual JSON785B
65 paired maps10982B, provider62 and consumer78/48 weak identities
exact, actual3/3 in4.8782s. Archive bounded core/serializer/source/test
identities separately; production source-set/driver and SourceFiles
migration remains pending, no split product stage or broken tests.
Actual descriptor path fields standalone ordinary4/4 on immutable CP98,
compile4.528480006s ELF399104B,111 inputs1373693B/2905 probes, link
1.521084465s17obj4535reloc115088B, target42 .270415132s, Strict
refusal3.447383937s,175 paired maps12140B, typed requested0/work0
no sidecar. Original Strict main crossed104 then actual obligation
129:12 ambiguous comparison rc1 4.835283657s no object/safety/
link/target. Production obligation pending. Includes original comparison
refusal, init facts corrected11112B accepted148864B but solver pending.
No full product, Strict or Native generation.


### CP100: independent candidate stopped at actual layout source observation

Actual independent prior CP99 source-set32750B exact11 selected
paths (actual isolated401587B, canonical combined401734B unchanged).
11/11 changed, maintenance8 CXX/link1 33.787488375s compiler37123504B,
stamps3 unchanged, installed SDK37849250B 1.117552339s. Actual first
provider compile rc1 .424896658s, prior counters preserved but actual
layout object/query0/0 vs intended1/6, first provider.cpp4:12 global
object outside scalar scope; stopped, no other8 controls or artifacts.
Physical candidate explicitly incomplete, not promoted; last verified
CP99 remains independent source-rule scope. Actual retained six
SourceFiles API consumer accepted65952B3.489434359s but observer
stopped retained Reader vs consumer C1/C2 D1/D2 variant; no link
or target, whole migration pending. Original strict_facts unchanged
4310B compiled95456B1.973317935s on same CP98, strong export and
two project imports solve_flow/valid_graph, no solver/target.
Includes original exact key comparison crossed to stable_sort refusal.
New descriptor correlation actual first ordinary compile rc1
4.383183740s native_tuple.hpp146:17 invalid comparison, no typed/
deps/object/link/target/Strict/main. No scope promotion, no replay,
no full Native generation or combined product.


### CP101: actual source layout observation now verified, diagnostic comparison context

Actual prior CP100 incomplete independent source-set32750B retained,
exact parity2 and diagnostic8, 10 differing; maintenance2 CXX/link1
22.752473111s compiler37127728B stamps3 unchanged; matching selected
SDK37853474B .658712584s. Cumulative layout11 scope now actual9/9:
provider rc1 .278550460s layout1/6 pending3 first provider.cpp10:1
function result/arity; duplicate layout .271919006s1/6 own refusal;
wrong order .287748089s0/0; duplicate identity .240929480s and alias
.270969812s1/6 own refusals; void .268547016s0/0 pending3; prior
structural .244136312/.263411118s0/0 pending0; contradictory .280766830
semantic failed. Mandatory physical/ABI pending, no artifacts.
Actual diagnostic context five actions: tuple and direct rc1
.590020642/.258554461s, valid rc0 .648464542s ELF5656B; first observer
escaped byte literal halted after three actual actions. Exact missing-only
resume actual soft .1.353394006s ELF576B/nonclass .551114351s rc1,
cumulative5/5 no replay. Sole actual vendor ordinary causal rc1
7.827758719s native_tuple.hpp146:17, both actual const
std::vector<unsigned char,std::allocator<unsigned char>> lvalues;
no semantic admission, no object/link/target/main.
Actual retained SourceFiles six plus accepted CP100 consumer missing
link/target2/2 PASS, image151928B link1.842224632s target42 .534464163s,
25obj6538 checked/5421 applied/2125TLS, 280 paired maps32503B.
Bounded source/input/memory/facts proof archived independently,
production source-set/driver/migrated stdin callers pending.
Actual local stable include order direct4/4, 4097 exact stable rows,
normal6 mappings591690B, real scratch ENOMEM transaction unchanged;
actual original includes crossed stable_sort to next append refusal,
no full formatter source promotion. Stages original3143B actual
same CP98 ordinary accepted47784B2.036618534s, remaining flow_cpu/
classify_cpu demands, no solver/link/target. No full Native generation.


### CP102: whole provider source-only rule and genuine selected byte-vector comparison

Actual independently coherent CP101 source-set32750B, exact rule8
and vector33789B, 9/9 differing, actual isolated toolchain401983B
(canonical combined402130B untouched), maintenance6 CXX/link1
23.068403695s compiler37131952B stamps3; SDK37858447B .713079175s.
Ten actual fail-closed source controls: provider .266520422s new
3 functions/3 returns/2 errors/1 value, layout1/6 pending3, mandatory
physical layout/ABI plus three return physical/lifetime pending
findings, first provider4:12. All negatives new0, duplicate layout
.265841541s, wrong order .250033148s, duplicate identity .267656055s,
duplicate alias .269611641s, void .278901888s, prior structural
.241314564/.225022497s, whole provider extra statement .317357159s
prior enrollment3 but new0; contradictory .288867580s semantic
assertion failed. No object or physical admission.
Actual selected byte-vector equality direct positive accepted then
observer tuple path mismatch, exact missing-only resume no compile
replay cumulative7/7, installed3/3 target42, exact two maps638B,
ELF48744B. Actual prior CP100 vendor input correlation ordinary
4/4 compile6.473585579s ELF505168B,111 inputs1377056B/2905 probes,
link3.095013014s17obj5712reloc143760B target42 1.342034038s,
actual2/20 controls,544 paired maps41949B, explicit requested0/
typed work0, Strict refusal4.576211583s. Actual fixture consumes
standalone helper only, not production obligation; no main.
Actual include-sort stable direct prior proof and now counted
reconstruction boundary/pass original5059B ordinary ELF99040B
2.987777988s58 deps strong plan_include_sort and retained lex_cpp,
bounded compile-only verified, no full formatter/link. Actual migrated
pptoken original1773B refused iostream1:2 .802849054s, migration
pending. Actual same CP98 stages_cpu5294B accepted116688B
6.713965258s, four retained provider closure only, solver fixture
pending. No full Native generation or product/ABI/Strict admission.


### CP103: actual preopt provider data observation and retained init-flow API

Actual independent CP102 source-set32750B retained, exact10 paths
including actual isolated407446B (canonical combined407593B untouched).
Host real LowIR checker 1+15 mutations, compile-link6.089459902s
image1273320B target0 .020436339s; no Native generation claim.
Actual maintenance7 CXX/link1 27.148253217s compiler37147416B stamps3,
matching SDK37873911B 1.080051908s. Actual provider diagnostic-only
rc1 .266310777s preoptPending true emitted3, actual data1 object,
6 items48B alignment16, sourcePending3, sole explicit physical
ELF/ABI and return lifetime/runtime unsupported. No output. Actual
whole extra statement .259891166s21 findings and wrong layout order
.297435323s13 findings rc1, pending3 but preopt false/all0. Prior
failclosed source diagnostics preserved, no optimization/ELF/runtime
admission. Genuine CP98 retained four init-flow provider objects +
actual accepted CP103 consumer176496B, retained-only observer
continuation, no compile replay. Actual internal21obj5368reloc147840B
link1.612408375s target0 .301167390s,120 exact paired maps13102B,
actual branch5 rounds/one diagnostic, linear2 clean and negative
assertions. Exact12 cumulative paths now bounded API verified.
Actual pptoken direct counted I/O 9/9 incl seven target42,12 events276B,
real EBADF/ENOSPC; original migrated1843B actual rc1 2.958021387s
source32 EXIT_SUCCESS undeclared, production pending. Actual include
lexer12114B same CP101 producer/consumer route ordinary ELF116112B
2.785001077s strong lex_cpp, pending full link. Actual original
CX Strict main immutable CP102 one rc1 12.688401170s crossed prior129
to obligation156:20 row.file ambiguous, no object/safety/link/target.
No full Native generation or combined migration admission.


### CP104: actual provider preopt normal returns and bounded counted/status helpers

Actual independent CP103 source-set32750B retained, exact6 source/
tests/doc including actual isolated409724B (canonical combined409871B
untouched). Host actual association1+13 mutations pass compile-link
1.763466291s ELF65056B target0 .013602214s. Actual6/6 differing,
maintenance1 CXX/link1 20.360193686s compiler37156824B stamps3,
SDK37883319B .728548314s. Three real diagnostic-only controls:
provider rc1 .257331457s preopt true, data1/6/48/16, exact return
functions3/regions8/instructions30/uses27/CFG3/error2/value1, pending3,
one explicit machine/ELF/ABI/lifetime/runtime unsupported. Extra
statement .265280939s and wrong-layout .278249940s rc1 preopt false/
all0 pending3 prior original diagnostics, no output or physical admission.
Actual counted I/O CP103 9/9 plus status CP104 4/4 (known exit helper
addition only), byte_output3796B exact prior CP26, IPPTokenStream1424B
unchanged actual configured, direct dependency receipts exclude pending
SourceInput/SourceBuffer. Exact independent helpers+tests8 verified.
Original pptoken1869B actual ordinary accepted main83960B3.027104074s,
four actual remaining project imports, whole migration/production
source-set pending; original observer and full group10 separate.
Actual descriptor typed-row standalone ordinary4/4: compile
5.254177706s ELF604448B/111 deps1377241B, link1.579689451s
17obj6837reloc168336B, target42 1.080982760s, Strict refusal
3.388515473s;965 paired maps79274B explicit typed requested0/work0.
Actual original Strict main crossed row boundary to SDK discovery
35:8 comparison const vector<string> lvalue vs prvalue rc1 4.357481850s;
no object/safety/link/target. Fixture does not include obligation,
production header pending. Actual same CP101 core15174B ordinary
accepted190912B3.682148274s71 deps, strong diagnostic/indentation,
12 actual project imports, pending link. Actual slot partition45159B
refused std::make_pair at276:24,2.929078094s no output. No full
Native generation or generic Strict admission.


### CP105: actual generic strict backend ABI barrier, standalone lookup and SDK queries

Actual independent CP104 source-set32750B unchanged, exact4 differing,
actual isolated414538B (canonical combined414685B untouched),
maintenance1 CXX/link1 21.371721472s compiler37192664B stamps3,
SDK37919159B .701953621s. Reuse prior actual mutated host proofs,
no replay. Three actual diagnostic controls: provider rc1 .262212234s,
pending3 preopt true return3, selection sealed1 structural1 attempt1
completed0 refused1 MIR0 retained0 pruned0. Genuine normal strict
backend refuses s40_return_invalid unsupported native ABI proof,
ABI parameter outside fixed direct scalar boundary; explicit physical
machine/ELF/ABI/return lifetime/runtime unsupported remains. Actual
whole extra .261211322s and wrong order .271804795s rc1, selection
all0/pending3, prior source diagnostics, no outputs.
Actual slot lookup standalone3/3, fixture47704B/93 IDs405433B,
internal17obj1703reloc57728B target42, 268 queries1885 comparisons
max8, one matched map9543B zero query allocation. Direct receipt
actual20 existing canonical headers byte equal retained configured,
private helper/fixture/direct observer/doc verified. Original
production corrected44993B actual same CP98 rc1 3.241684730s
source369 emplace, prior make_pair crossed, no object/link/target;
production/original observer separately pending. Actual unchanged
EmitPPTokens2075B same CP103 accepted31528B2.629944362s, remaining
PPLexer and SourceLineCursor actual imports, no link. Actual same CP101
cpp-layout211984B2.712182128s and preprocessor79032B2.466601427s
accepted, no full formatter link.
Actual standalone SDK single query direct4/4 on immutable CP104
compile3.569158432s ELF49688B/46 deps169393B, link1.559867829s
10obj1538reloc41072B target42 .037862997s, actual151 queries17/134
and three maps263B, Strict refusal1.804994033s. Does not include
production SDK discovery header. Actual original Strict entry crossed
prior35 comparison to SDK discovery85 nodes.at roots.front no member
rc1 4.523646043s no object/safety/link/target, production pending.
No full Native generation or broad Strict/ABI admission.


### CP106: local numeric own Course ABI observation, selected map at and slot append

Actual independent prior CP105 source-set32750B retained; exact9
rule + selected map header1, actual isolated415394B (canonical
combined415541B untouched). Observer-only preflight wrong numeric
constants corrected before any action, first actual10/10 changed
maintenance4 CXX/link1 43.996647226s compiler37192872B stamps3,
SDK37919994B .934907946s. Host real updated native_strict_abi.o
199456B plus exact prior30 LowIR/support objects,1 shape/generic
refusal/16 mutations PASS, compile-link7.558668375s image1392968B
target0 .021361335s. Three real diagnostic controls: provider rc1
.277090932s pending3, sealed1 structural1 attempt1 completed1 refused0,
MIR11 retained3 pruned0 own ABI entries3, ABI functions3/calls0,
param6/return6/regs6/stack0/symbol0. Explicit own ABI selection
observed no final proof, physical machine/ELF/ABI and return lifetime/
runtime unsupported. Whole extra .276024012s and wrong layout
.270389202s all selection/ABI0 pending3 original findings, no artifacts.
Actual selected map at direct6/6 and installed4/4; actual ELF69616B,
55 inputs161063B installed428 probes,10obj1787reloc45168B image,
selected stdexcept1/1 EH2 RTTI1, hit12 maps981B/miss11 maps917B
all released, three true typed misses and const mutation/Strict reject.
Actual original Strict causal crossed SDK discovery85 map.at to
113:48 no viable,8.963321724s rc1 no object/safety/link/target.
Actual standalone slot append3/3, fixture38064B/91 IDs393061B,
internal17obj1628reloc53632B target42,192 ordered pairs,
two matched reserve maps1614B zero append allocations. Direct
actual20 existing canonical headers all byte equal configured,
private helper/direct fixture/observer/doc verified; actual production
45084B crossed previous append, refused tls->at403:36 on CP98
2.737097649s, pending original source/observer. Actual SourceBuffer
39064B and PPLexer121768B ordinary same CP103 accepted, no full
tool link. Actual module imports53216B accepted and Cpp2 original
source261:31 refusal on CP101, no full formatter. No full Native
generation or generic ABI/Strict admission.


### CP107: actual diagnostic-only generic and exact bounded machine witness

Actual independent CP106 source-set32750B retained, exact6 changed,
isolated418573B (canonical combined418720B untouched), maintenance
1 CXX/link1 66.279814281s compiler37207096B stamps3, SDK37934218B
1.766603157s. Actual host prior CP65 configured object_file.o link
2 shapes+18 mutations PASS compile-link3.053452598s148232B target0
.090677742s. Three real diagnostic controls: provider rc1
2.900911138s pending3, selection completed1 retained3 MIR11 own ABI3;
generic machine3 functions20 instructions47B/0 branch/23 relocs/
7 sections/9 symbols; independent exact3 functions20 instructions47B
8 stores3 returns. Global validatedMachine false and global machine
counters all0. Two explicit findings diagnostic machine store witness
observed/no final proof and physical machine/ELF/ABI/return lifetime/
runtime unsupported. Actual extra statement .495856653s and wrong
layout .528679206s rc1 all new generic/exact/selection0 pending3,
prior findings; no artifacts. No final machine proof or emission.
Actual standalone SDK report parser stack ordinary4/4 on immutable
CP106 compile5.257426924s ELF719168B111 deps1379853B/2922 probes,
link2.003542664s19obj8817reloc233872B target42 .543106773s,13 inputs/
15 scopes,351 maps/releases28040B, explicit typed requested0/work0,
actual Strict refusal4.024364310s. Fixture does not include product
SDK discovery. Original Strict entry once actual rc1 4.107777487s
crossed callback113 to discovery134:12 mixed report root path
ambiguous, no object/safety/link/target. Actual TLS direct first
ordinary refusal3.020568895s selected unordered_table47:14, no
original or output. Actual same CP103 lexer dependencies four
ordinary originals accepted reader35704/char6896/punct35480/
literals44312B, 10.696629764s total, pending real tool link.
Actual Cpp2 utility source boundary passed, original15577B same
CP101 rc1 assignment source293:9 3.689250036s, no object/full formatter.
No complete Native generation or general physical/Strict admission.


### CP108: actual placed and decoded in-memory ELF readonly data witness

Actual independent CP107 source-set32750B retained, exact6 changed
including isolated421793B (canonical combined421940B untouched).
Maintenance1 CXX/link1 47.615826214s compiler37211592B stamps3,
SDK37938714B .761970145s. Actual host2 shapes+16 mutations PASS
with prior object_file.o exact, compile-link1.268179342s123144B
target0 .013332085s. Three genuine diagnostic controls: provider
rc1 .274861257s pending3, source layout1/6, exact machine3/20/47/8/3,
preopt/placed/decoded readonly data each1 object/6 items/48B/alignment16;
one actual in-memory diagnostic ELF roundtrip2944B. No emitted object,
validatedLowIR/Machine/Object/ABI false, explicit readonly data/ELF
observed/no final proof and physical/ABI/lifetime/runtime unsupported.
Extra .279375153s/wrong order .253074621s rc1 pending3, all new
placed/decoded/ELF/machine/preopt0/flags false, prior diagnostics.
Actual corrected TLS standalone3/3 same CP98, fixture63728B91 IDs392948B,
internal17obj1774reloc57728B target42,385 real queries unchanged
node/type/storage,5 matched maps451B zero query-window maps, actual
20 existing canonical headers match retained configured. Exact helper/
corrected fixture/direct observer/doc4 verified; CP107 failed direct
retained, production45151B same CP98 crossed TLS403 then refused
501:13 out.partitions.emplace_back(),14.021987902s no artifact;
production/original observer pending. Actual same CP103 Unicode/
UTF8/stages/hints four originals 4/4 accepted,16112/591296/47784/
138944B,32.755305231s total, first observer preflight before compiler
preserved. No tool link. Actual Cpp2 owned gap boundary passes
original15663B rc1 source344:25 no member3.043032239s. SDK report
path fixture actual first ordinary rc1 4.164662652s native_functional24:9
static assertion, no object/link/target/Strict/main; pending full.
No complete Native generation or generic final proof.


### CP109: actual provider-local full-expression lifetime witness

Actual independent prior CP108 source-set32750B, exact8 differing,
actual isolated422615B (canonical combined422762B untouched);
maintenance8 CXX/link1 21.021539474s compiler37224960B stamps3,
SDK37952082B .655292610s. Host actual2 shapes+27 mutations PASS
compile-link1.583679058s31944B target0 .014463827s. Three real
diagnostic controls: provider rc1 .280786959s pending3, lifetime
closures3/destructors11/returns3, regions0/materialized0/cleanup0,
all validatedLowIR/Machine/Object/ABI false. Explicit local lifetime
and physical observations/no final proof, physical machine/ELF/ABI
and return lifetime/runtime proof remain unsupported. Extra
.257815144s/wrong layout .261605777s rc1 pending3 lifetime all0,
prior diagnostics. No emitted object, caller/exceptional/runtime
or final ABI/lifetime admission.
Actual standalone default partition append3/3 same CP98,
fixture90928B/83 IDs332001B, internal17obj2011reloc61824B target42,
16 defaults32 distinct payloads,33 paired maps4743B zero append
window maps, exact19 existing canonical dependencies byte equal
configured. Helper/fixture/direct observer/doc verified. Actual
production45275B crossed all three default append sites then
source815 std::sort undeclared rc1 2.876378871s no artifact,
production/causal observer pending. Actual same CP103 four CPU/
splice/state/whitespace originals accepted116688/41160/59392/
40680B11.022398239s total, pending link. Actual Cpp2 guarded
resize boundary passed original15664B source366:33 no viable
call rc1 2.535595241s, no output/full formatter.
Corrected standalone SDK report paths real ordinary4/4 on immutable
CP108: compile4.545967721s ELF437560B111 deps1375790B/2921 probes,
link1.581976507s17obj5200reloc131472B target42 .621360533s,
actual2/36 all38,487 matched maps32731B, typed requested0/work0,
Strict refusal3.375021749s. Fixture includes existing descriptor
text/filesystem only, production SDK discovery absent. Actual
original Strict entry crossed134 then native_sdk_discovery.hpp144
invalid comparison both const vector<string> lvalue rc1
4.295756670s no artifact/safety/link/target. Production pending.
No complete Native generation.

### G1 checkpoint 110 — bounded actual normal destination handoff and direct helpers

One coherent independent configured maintenance producer: five exact changed
paths, actual 1 CXX + 1 link in 13.537382387s, compiler 37239624B,
three retained build stamps unchanged, existing selected source-set 32750B,
independent toolchain 422615B unchanged (canonical combined 422762B remains
pending). Matching actual freestanding-runtime SDK 37966746B installed
in .761451564s. Native generation remains zero; no combined source-set claim.
Actual host matcher 2 shapes + 20 mutations, 64776B, 1.487357235s compile-link
and .024813841s target0. Actual ordinary same-Program source-only group
rc0 1.215207653s, ELF4592B/report146887B, 3 provider closures/11 destructor
checks, four destination owners/12 caller destructor checks/10 regions/
six reads; slots 0,1 provider3 calls1,15 return7 lastStore6; slots2,3
providers1,2 calls29,50 return10 lastStore9. No materialized destructors,
cleanup entries or final lifetime transfer; generic initialization
unsupported and four mayUnwind calls retained. Actual unguarded/wrong guard
ordinary compile controls .509007040/.492736815s, both no plan, all handoff
counts0, no target or generalized exceptional/Strict/ABI proof.
Actual standalone diagnostic stable heap role on retained CP98 direct3/3:
132 rows/66 equal groups/264 metadata owners, 1351 comparisons, zero
sort-window mappings, 268 matched maps/releases59998B, target42; exact
private helper and test consumed, unchanged prior headers. Original
partition provider crossed sort but next selected unordered_table.hpp47
refused ordinary rc1 2.861366836s, no artifact; production pending.
Actual same CP103 six pptoken leaves accepted, 20.537385832s; graph link
and whole tool still pending. Actual Cpp2 final newline borrowed boundary
passed; original same CP101 failed selected algorithm_primitives.hpp24
mixed owner/view compare 6.406658705s, no object. Runtime component order
standalone actual cumulative4/4: 107 ordered ownership queries and target42,
52 exact maps/releases5486B including precise 48B actual static destructor
registration; missing-only Strict refused 3.611976341s, no positive replay.
Actual consumed standalone component helper969B, not production obligation
or discovery. Original Strict main crossed prior144 to SDK discovery157
mixed path equality rc1 5.090416262s, no object/safety/link/target.
No complete Native generation or whole product/Strict admission.

### G1 checkpoint 111 — bounded effect reconciliation and retained original pptoken

Actual coherent independent maintenance producer exact five changed paths,
1 CXX + 1 link in 13.405652006s, compiler37254336B, 3 stamps unchanged,
selected prior configured source-set32750B and toolchain422615B unchanged;
canonical combined422762B remains pending. Matching actual SDK37981458B
installed .742707082s. Actual host numeric 2 shapes +22 mutations,
compile-link4.994238551s/688768B, target0 .026167625s. Actual ordinary
same-Program group rc0 1.327561588s ELF4592B/report148344B: five definitions,
four leaf definitions, eight paired call rows, four local mayUnwind and
exception sites, eight projected false with all eight unknown declarations
retained, eight without local handlers; prior normal handoff3/11/4/12/10/6
remains. Calls1/3,15/17,29/31,50/52, provider local true and tag local
false; no replacement of local effects or general no-unwind contract.
Controls actual rc0 .504503908/.557165475s, both no handoff and effect
plan/all counts0; no target, exceptional or final lifetime/ABI admission.

Actual retained original standalone pptoken necessary graph 22 same-CP103
objects1725376B, 61 project edges, 52 selected runtime remainder, 61
canonical dependency paths1513121B. Actual 39-object internal link
762240B/4.113200528s, 11620 checked / 7860 applied / 2895 TLS; actual seven
target modes 0/1, 31 matched mappings1989B, full eighth action total
4.821051695s. Exact fixture, runner, original sources, object and source-set
identities and executable preserved separately. This is not full configured
source-set/TEST_RUNNER or other migrated tool proof; no partial production
promotion while shared input and report publication integration pending.

Actual standalone slot TLS use count direct3/3, 132 updates/66+66 counts,
four new-key maps and 128 repeats zero allocations, target42; real helper
and fixture plus 20 unchanged exact prior dependency headers. Original
slot partitions now ordinary accepted on same CP98:45084B source,
535640B object /3.198691497s, 97 IDs451149B, strong demands present,
sole named project init_diagnostics. Preserve full 33-path six-role group
separately pending actual API observation; no solver/CFG/general Strict claim.
Actual Cpp2 original current15775B accepted on same CP101
4.149418417s ELF170416B/60 input IDs, strong layout_cpp2 10701B, six
physical project imports including three new named demands, seven source
headers exactly committed. Combined 12-path bounded source acceptance only;
no full formatter link/target. Actual component-path standalone4/4 119
semantic cases, 1589 matched maps/releases121824B, 112 inputs1376807B,
490560B ELF, link17obj5626reloc139664B target42, Strict refused. Actual
fixture and new independent component helper consumed; eight committed
source headers byte-identical; production discovery absent. Actual original
Strict main crossed prior157 to discovery168 mixed BMI comparison, rc1
4.510459692s, no object/safety/link/target.
No complete Native generation, no whole product or Strict admission.

### G1 checkpoint 112 — actual selected caller ABI observation stops fail-closed

Actual incomplete independent maintenance candidate: exact13 changed paths,
73 CXX + one link in 49.428841077s, compiler37282192B, 3 stamps unchanged,
independent toolchain423062B; current combined423209B remains pending.
Matching candidate SDK38009314B installed .928357878s. Actual host numeric
2 shapes+19 mutations pass, compile-link2.794344407s/98456B, target0
.061427558s. First actual ordinary group compile rc0 4.124431983s,
ELF4592B/report148558B, but actual report selectedCallerAbi sealed=false,
sealFailure=actual first parameter; observed=false/no-sealed-caller,
caller=null, all new counts0 and rows empty. Exact compound predicate
checks type/classes/shape/pass/alias/object extent, no raw first-parameter
fields in report, so no particular subfield inferred. Runner stops rc1;
remaining two controls not invoked, no target or generic ABI/final
lifetime/exception/Strict admission. Previous CP111 is last fully verified
coherent producer; physical CP112 retained explicitly incomplete.
Actual existing slot partition fixture ordinary first consumer refused
test-only std::abort line14:9, 3.102588250s rc1/no artifact; no provider
replay or API link. Actual unchanged posttoken2259B same CP103 refused
iostream 4:2 .620966573s no object. Actual unchanged formatter Cpp2
contracts6120B same CP101 first refusal source172:18 no viable call,
2.403439351s, remaining two providers not attempted. Production pending.
Actual standalone SDK optional module BMI/OBJ helper and 21-case fixture
direct4/4: compile6.806539522s/410688B, 112 inputs1375537B, internal17obj
4832reloc123280B link2.422275371s, target42 1.201544322s, 325 matched
maps/releases26496B; actual Strict refusal7.936292207s. Fixture and
new shared module path helper consumed, eight exact existing index
dependencies, production discovery absent. Actual original Strict entry
crossed prior168 to discovery180 mixed record symbol equality, rc1
4.633579443s no object/safety/link/target.
No complete Native generation or whole product/Strict admission.

### G1 checkpoint 113 — actual retained scalar partition/CPU flow closes

True retained ordinary CP98 six-object bounded partition API actual3/3:
corrected existing unit8006B compiled223808B/92 IDs399977B in
6.723936981s; exact common inputs and three actual project imports,
retained-only ELF observer correction approved after exact weak literal
roles. No consumer/provider replay. Actual internal link1.648250640s,
22obj10767 reloc, executable283008B. Actual target0 .446053498s
461 matched maps/releases184938B, no outstanding maps; five real CPU
solved graphs and existing scalar partition/negative guards. Six actual
provider/consumer dependencies 32 canonical paths209016B; every path
outside exact 51-path source/test/doc group byte-identical to retained
configured source. Six previous direct role gates retained; original
provider accepted CP111, actual API now passes. No whole compiler/Strict/
general alias/TLS/runtime admission, no GPU.

Actual exact6 causal maintenance corrective build from incomplete CP112
independent source/cache, 4 CXX+1 link39.786756654s, compiler37283552B,
three stamps unchanged. Independent toolchain423062B unchanged,
canonical combined423209B remains pending. Actual new targeted host
compile-link rc0 2.199483580s/25120B, target aborted rc-6 .135713938s
at reject baseline assertion line14, actual equality implementation
ignores reserved aggregate shape field; fail-closed observer correction
incomplete. No SDK installed, no actual group or remaining controls
attempted. Last fully verified coherent producer CP111. Preserve
physical incomplete candidate/host evidence separately.

Actual original posttoken writer counted source ordinary accepted31336B
2.267773290s, eleven real writer exports/two project naming imports;
no fixture/product/full integration yet. Actual Cpp2 three independent
provider frontiers: imports148:21 rc1 2.161199285s, contracts boundary
passed (6120→6191B) then186:35..43 rc1 3.044596859s, params43:40 rc1
2.388502702s. No objects/link/target. Pending source scopes only.
Actual standalone SDK export symbol fixture22 cases direct4/4 on fully
verified CP111, compile13.860956670s/396112B, 110 inputs1369893B,
link17obj4573reloc119184B 2.014683251s, target42 .377470586s,
146 matched maps10316B, actual Strict refusal4.760187551s. Seven
existing source headers byte-identical to index, production discovery
absent. Actual original Strict entry crossed symbol180 to discovery191
mixed include path comparison, rc1 4.704154681s no object/safety/link/
target. No complete Native generation or whole product/Strict admission.

### G1 checkpoint 114 — precise selected caller MIR ABI observation closes

Actual exact4 corrective coherent producer from the CP113 incomplete
physical source/cache, 4 CXX +1 link21.453373647s, compiler37283664B,
3 stamps unchanged, independent toolchain423062B versus canonical
combined423209B pending. Actual causal host2 roles+13 mutations,
1.309963380s compile-link29264B, target0 .018759912s; retained failed
reserved field mutation now rejected, plus result/second-parameter checks.
Actual matching SDK38010786B installed .698881021s; last fully verified
coherent candidate advances from CP111. Historical CP112 and CP113 failures
remain separately preserved. Actual previously unrun corrected ordinary
same-Program group rc0 .901423223s ELF4600B/report151182B, sealed/observed
true caller4, eight direct MIR calls, provider4/tag4/register arguments12/
stack0. ALL actual first params pointer8/object extent24/classes0/default
shape true; provider pass1/alias2 and tag pass0/alias0 resolves original
selected first-param mismatch. Provider calls1/15/29/50 signatures2/2/0/1
MIR2/16/30/47 masks192 Void/reg255/parts0; tags3/17/31/52 signature4
MIR4/18/32/49 masks128 U8/reg0/parts1. Prior handoff/effect observations
unchanged; generic unknown/initialization/exception effects preserved.
Actual unguarded and wrong guard .527512821/.545590776s ordinary rc0,
sealed false prerequisite/no-sealed-caller and all counts0. No target,
generic ABI/codegen/final lifetime/Strict admission.

Actual original reaching-definitions provider2899B CP98 rc1
2.805776801s, source42:41..46 before vector<set<uint32_t>> invalid
comparison, no object/link; preserve first refusal. Actual two same
CP103 naming providers 30496B/.900275086s and 6696B/.898104495s,
whole2.031510345s; counted writer fixture/link and source integration
remain pending. Actual three Cpp2 counted role source boundaries pass,
three independently observed original refusals: imports164 no viable
call2.260933619s, contracts selected algorithm24 owner/view comparison
2.271486465s, params150 undeclared2.413226168s; no object/link/target.
Actual standalone core-headers path33 cases direct4/4 matching CP114,
compile4.905716280s 577176B/111 IDs1376610B, link17obj6332reloc156048B
1.961753417s, target42 .704152600s,479 maps/releases38481B, actual
Strict refused3.724831838s. Eight existing index headers exact; not
production discovery. Actual original Strict entry crossed prior191
to discovery200 core BMI comparison, rc1 4.413149634s no artifact/
safety/link/target. No complete Native generation/whole product or
general Strict/final ABI admission.

### G1 checkpoint 115 — bounded actual physical caller ABI and counted writer

Actual exact10 coherent independent maintenance producer build8 CXX+1 link
50.101674632s compiler37308632B, 3 stamps unchanged; actual independent
toolchain425327B vs canonical combined425474B pending. Matching actual
SDK38035754B installed .825236690s. Actual host2 shapes+20 mutations via
previous configured object_file.o, compile-link2.472258408s/177840B,
target0 .041612802s. Actual ordinary source group positive rc0
.986102173s ELF4592B/report151875B, physicalCallerAbi observed true:
generic5fn/80 instructions/269 bytes/22 branches/43 relocs, frame96,
four owners, eight calls/12 register args/zero stack args, six reads
and four tag tests, caller212B55 instructions, tag10B5 instructions,
eight call relocations. Slots frame -24/-48/-72/-96, provider call
offsets22/72/118/167 tag31/81/127/176 reads1/1/2/2. Genuine two
ordinary controls .509886407/.508321736s rc0 no selected caller and all
new counters0, prior generic local/exception/unknown effects unchanged.
No target, final result semantics, general ABI or Strict admission.

Actual standalone PostTokenWriter API5/5: retained three CP103 matching
sources writer31336B and naming30496B/6696B, real consumer25240B,
internal link57736B, three target42, total4.440451439s. Actual dependency
role private writer/source and fixture, previously committed pptoken_io,
remaining exact existing dependencies. Original posttoken2427B ordinary
accepted76136B 3.025311126s; whole entry link, source-set/other providers
still pending. Actual original observer checks pending entry/source-set,
not staged; standalone bounded writer source/test/docs only.
Actual reaching state equality direct3/3 256 queries/24 node identities,
29 exact maps/releases3051B, no query allocation. Real private helper
and fixture consumed, others existing exact dependencies. Original
provider crossed state equality but next source55:13 nested set cursor
to vector range construction refused rc1 9.205507720s no object; pending.
Actual Cpp2 independent boundaries all pass: contracts actual same CP101
accepted75808B/56 deps/2.792822971s strong675B zero project imports;
params98336B/58 deps/2.967026685s strong14310B sole matching lex_cpp,
12 ordered adjacent boundary calls. Four source headers of each exactly
committed; only bounded two accepted source roles promoted. Imports
actual rc1 2.581318012s mixed comparison, its source pending; no full
formatter link/target/runtime params claim. Actual shared optional
core-module BMI/OBJ helper and 21-case fixture direct4/4 CP114,
compile7.055849644s/426040B/112 deps1375974B, link17obj4979reloc127376B
2.322637908s, target42 .903037079s,339 maps/releases27646B, actual
Strict refusal5.033182648s. Actual helper721B consumed, eight existing
index inputs identical, production discovery absent. Actual original
Strict main crossed core BMI/OBJ to discovery211 mixed export symbol
comparison rc1 4.370882247s no artifact/safety/link/target.
No complete Native generation/whole product or general Strict.

### G1 checkpoint 116 — actual bounded scalar/control trace association

Actual exact9 coherent independent maintenance producer build4 CXX+1 link
48.668160188s, compiler37338352B, 3 stamps unchanged, independent
toolchain425327B unchanged versus pending canonical425474B. Matching
actual SDK38065474B installed2.703789543s. Actual host2 shapes+17 mutations,
configured actual object_file.o, compile-link3.829319134s192200B,
target0 .038412938s. Actual ordinary positive group rc0 8.115710451s
ELF4592B/report152061B, normalCallerScalarControl sealed+observed true,
hypotheses1024, LowIR nodes71 / machine nodes33, predicates10/events14/
returns5. These are hypothetical bounded scalar/control traces, not
program execution or final result/ABI/exception/lifetime proof;
generic local and exception/unknown effects remain unchanged.
Actual unguarded and wrong guard ordinary controls rc0
2.220955243/1.627464075s, both no-control-seal, all new counters0,
lexical0. No target or generic Strict admission.

Actual standalone reaching typed append role direct3/3, 4 rows/133 IDs/
67 owners,71 matched maps/releases6109B, exact row ledger0/1/1/1.
Prior state equality direct3/3 retained; current actual original
reaching_defs2999B same CP98 accepted136832B/91 IDs378643B
3.431661240s, strong demanded export, zero named project imports.
Exact11 bounded source/direct+compile-only group, every outside
actual dependency matches configured existing bytes; not solver API
target or general initialization/lifetime/Strict admission.
Actual unchanged original PostTokenizer12049B same CP103 ordinary
accepted38512B in5.188269062s, actual named C1/C2/next. Full standalone
posttoken closure still pending, no source-set or link claim.
Actual Cpp2 listed macro membership source boundary passed, original
imports8155B same CP101 accepted80864B/56 complete dependencies
5.683292938s, strong6273B, no project imports. Four unchanged
source headers byte-identical to index. All three Cpp2-specific
provider original sources now accepted ordinary, combined12
source+boundary/test/docs. No full formatter link or runtime
params fixture yet. Ten matching objects retained; seven core
direct imports remain. Actual standalone SDK core export symbol
24 cases direct4/4 matching CP115, compile31.244311936s ELF398576B,
110 inputs1370087B, internal17obj4624reloc119184B link5.407205695s,
target42 .503627993s,156 paired maps11658B, actual Strict refusal
5.710099677s; seven existing source headers identical to index,
production discovery absent. Original Strict main crossed prior211
to discovery223 mixed system header path comparison, rc1 4.304190918s
no object/safety/link/target.
No complete Native generation or whole product/general Strict.

### CP117–118 — focused Native `cx formal` v1 actual gate
CXC Native typed Program report adapter and explicit pending/not-applicable/refused/observed states; no final admission from ordinary observation. Actual maintenance build and typed host 2+9, development-only receipt ledger 7 checks (no prior compiler replay), pinned Linux PIE CXC process 7 controlled invocations, actual selected process SDK package 9 controls. Actual coherent compiler 37367176B, selected SDK 38111769B. Initial mounted-output report timeout preserved as incomplete, not accepted; local-native-output genuine dogfood 8/8 subsequently produced three actual ordinary Program observations and four genuine Strict compiler cases plus invalid missing source. Five observed normal caller obligations and five pending on positive, finalAdmission false. Strict acceptance only for actual bounded safe fixture, CFG refusal, ABI unsupported/pending, frontend failure and absent-source invalid distinct. Actual focus product five TUs, process/runtime selected native link 287128B; real dependent incremental recompile2+retained3, no generic interpreter widening, no Hosted fallback. Actual parser18 controls, report decoder5/5, evidence fixture12 controls and real help/presentation, no repeated provider/target except separately documented observer-only recovery. Full configured CX main/CMake/catalog and generic caller integration remains uncompiled wiring draft; shared contracts exercised by focused tool only. No whole Native self-bootstrap, generic Strict/ABI/lifetime/exception proof, or S40 formal closure. V2 proposal separate.
