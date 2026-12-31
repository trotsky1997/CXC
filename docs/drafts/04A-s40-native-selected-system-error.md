# S40 CP30 selected system error identity prerequisite

Actual CP29 original Native CX main stops at src/filesystem.hpp:2:2
filesystem (14.740425904 s concurrent compile, 15.561813934 s
outer, no object/link/target). Actual original src/main.cpp,
cli_directory.hpp and cli_manifest_path.hpp require current
directory, owned paths, symlink_status, canonical and real
std::error_code/message semantics. Actual source usage counts
343 std::error_code references, 53 no_such_file_or_directory, 31
make_error_code calls. Existing S35 LocalDirectory leaf-only
contract cannot replace these path semantics. This change is
only the separately necessary error dependency; no filesystem
header or broader filesystem facade supplied yet.

Use genuine existing sdk/runtime/include/cx/system_error.hpp
identity and mapping design, selected explicitly as its own
finite Linux x64 ordinary source provider (no host bits header).
34 previously supported errc mappings plus zero; actual selected
CX errno values, unknown retains system-category identity.
Standard system and generic category objects cross TUs, real
virtual custom category behavior; equality and total identity
ordering for selected flat addresses. No generic enum
conversion, hash, formatting, arbitrary POSIX/code or full
standard completeness claim. Preserve existing unselected
provider source for other actual SDK configurations.

Actual selected cx_strerror/error text, private fallible owned
string append adapter (not public generic raw API), selected
runtime_error's refcounted owned message. Real bad_alloc on
failure, typed catch, nonthrowing copy/assignment and retained
code/category; errno restoration around error message assembly.
Native direct provider physical ELF/rtti/symbol evidence, two
genuine independent consumer TUs, cross-TU category identity,
35 mapped/zero entries, unknown and custom distinct category,
comparisons, message/copy/throw/catch, actual custom bad_alloc
propagation, deterministic impossible counted append verifies
failure without touching prior data. Actual mapped allocation
and release trace, strict unproved dynamic category/heap refusal.
No full Native JSON, filesystem or bootstrap claim.

Primary C++ draft [syserr] https://eel.is/c++draft/syserr,
[syserr.errcat.objects] https://eel.is/c++draft/syserr.errcat.objects,
[syserr.syserr] https://eel.is/c++draft/syserr.syserr.
Exact selected archive validation/package follows actual physical
provider evidence with separate owner; no generic acceptance.
Evidence pending.

Actual first direct selected source PASS outer 2.722522630 s.
Raw system-error-source. Provider compile .488593986 s,
54440 B ELF/35 actual input identities; physical readelf
.036297273 s, raw 120269 B includes 168 sections, 198 symbol
table rows and 61 exact COMDAT groups from actual inline selected
string owner, arithmetic/category/RTTI members. Actual provider
imports selected cx_strerror, cx_errno_location, stdexcept,
allocation/memory, EH/RTTI, guard and atexit; only actual
physical inventory is eligible for the separately owned finite
archive verifier, not a general weak/COMDAT allowlist.
Other TU .481137098 s /15888 B/36 inputs, consumer
.507329931 s /59256 B/39 inputs; both accepted complete.
Internal link .338398175 s, 14 objects, 2413 relocations,
61592 B image, 255 input sections/917 input symbols/2642 input
relocations checked, runtime EH2/RTTI1 and actual TLS state,
selected stdexcept1 and stdio2. Target42 .122082909 s,
95 exact physical mappings and 95 matching releases, no
outstanding mapping. Actual target checks all 35 mapping rows (34 named plus zero), identity across the two TUs, generic/system/unknown
and custom distinct category semantics, ordered comparison,
owned prefix/copy/catch and typed bad_alloc propagation, errno
and impossible count preserving prior text. Strict negative .455764483 s rc1, 64 errors, accepted=false,
objectBytes=0; first actual CXN0001 errno.hpp:5:1 enum outside
checked named scoped fixed unsigned-byte declaration. No Strict
dynamic class/heap claim. No previous checks repeated.

Actual CP30 matching installation selected the separate explicit
freestanding-system-error component: two real headers 5922 B,
one actual 54440 B provider member, 58682 B archive. First
installed observer stopped before invoking CXC because it still
expected old stdexcept include root (.060352609 s outer).
Preserve original observer receipt; use exact selected new
component path and verify actual separate link archive
decoded1/selected1 plus existing stdexcept decoded1/selected1.
No prior actual direct action repeated; first installed actual
consumer remains to be run.

Actual corrected-component installed first positive PASS outer
3.962087194 s, raw system-error-installed-component. Exact
matching installed-g1-cp30-alias-system-error-fs-paths-runtime:
other TU 2.082329271 s /15888 B/36 input identities, consumer
1.183838701 s /59256 B/39 input identities, accepted complete
with actual new selected and existing stdexcept/string paths.
Internal link .318907217 s, 14 objects/2413 relocations/61592 B
image, runtime EH2/RTTI1. Actual separate system-error archive
decoded1/selected1 and stdexcept archive decoded1/selected1.
Target42 .187833297 s with 95 exact matching map/release pairs.
No source overlay, project-owned explicit provider, prior
direct gate or negative rerun. Full filesystem header and
Native Strict self-bootstrap remain unproved.
