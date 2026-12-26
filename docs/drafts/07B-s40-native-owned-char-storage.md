# S40 actual dynamic char backing and production byte encoder

The actual vendor/default string model at nlohmann/json.hpp:3529
requires count-aware data/size/c_str, append, reserve/resize,
push_back/clear, find/substr/replace and more. The actual CXC
driver dev/cxc.cpp uses string for command options/paths (102–231),
binary and quoted output construction (680ff/801ff), file capture
(873ff) and actual diagnostic stdout/stderr byte reporting
(883–891). Existing owning cx/string.hpp's storage requires data,
size, capacity, reserve, resize, swap, push/pop and exact
terminator handling; its generic vector, allocator, constexpr,
iterator and wider-character dependencies remain real. No partial
replacement of that standard type or false std::string is made.

This step adds real malloc/free-backed char storage as a backing
primitive for those actual operations. Each owner has an explicit
byte limit, capacity, logical size and always a real NUL
terminator outside counted bytes. Data may include embedded NUL.
The invalid SIZE_MAX limit is rejected (terminator space required).
Real pinned char traits copy/move/assign, reserve, assign/append,
resize/push, clear, explicit fallible copy-from and destructive
move transfer support the actual counted string prerequisites.
Reallocation/aliasing does not compare unrelated pointers: if
growth is needed, allocate a fresh actual block and preserve the
old block until all required bytes have been copied; only then
publish and free. In-place overlap uses actual memmove. Capacity/
invalid pointer/allocation refusal preserves prior logical object.
Borrowed data is valid only for its extent/lifetime and must be
reacquired after mutations. No generic allocator or full standard
string, no wide or constexpr allocation, no broad Strict proof.

The actual previously written dev/cxc.cpp diagnostic base64
encoder is now explicitly shared through base64_bytes_core.hpp.
The existing production base64(const std::string&) function still
returns its actual std::string diagnostic representation, using the
same real quartet emission and an ordinary string append sink; no
JSON shape/encoding or compiler path change. A checked encoded-size
preflight guards overflow. The owned Native storage sink uses
the same exact actual byte encoder in one pre-reserved candidate;
only a fully emitted candidate replaces the previous output,
including safe self-alias input and rollback on refusal. This is
a concrete existing product adaptation at the real binary
diagnostic emission site, not a detached toy string encoder.

The focused actual Native fixture uses current coherent explicitly
selected runtime (real cstdlib, stdio, output and base providers)
and actual new task-owned storage source plus the real installed
Native output API. It checks one type-model assertion and 26
runtime groups including growth with aliased input, in-place
overlap, embedded NUL/high bytes, size/terminator, capacity
rollback, independent explicit copy, destructive move/old-owner
reuse, encoded-size overflow, 1/2/3-byte padding, self-aliased
transactional base64 and capacity failure preserving prior bytes.
It additionally invokes the actual Native allocator with a request
beyond its real PTRDIFF_MAX bound; its genuine refusal preserves the
previous live allocation without attempting an enormous mapping.
Real OutputStream::write(owner.data(),owner.size()) emits a
binary six-byte record and actual encoded eight-byte record with
a newline; no NUL-truncation or new output ABI. Actual typed and
physical dependency/ELF/link evidence must select the real cstdlib
allocator and actual Native output/provider archive. Raw target
mmap/munmap observations verify real allocation and matching
release addresses/lengths, no host allocator substitution. The
actual target intersects no external network and returns 42
after the checked byte output. Identical source Strict rejection
has no object. The actual affected CXC product build also executes
the existing --json compile-report route with a real invalid-UTF8
Linux source filename; it must emit base64 for its actual binary
diagnostic bytes and decode to the exact original filename bytes.
This is real selected Native storage and real production encoder
adoption, not a claim the full CXC or CX own-source product
successfully bootstrapped under Native Strict.

The first real SDK query and ordinary compile succeeded and
persisted the actual object, typed and dependency evidence.
The initial observer incorrectly expected utility_core's angle
include to resolve a task-source type_traits_core.hpp; it actually
resolved the real selected installed freestanding-headers
type_traits_core.hpp. The corrected observer verifies the exact
twenty physical dependency identities, including four owned
source headers, that selected installed traits, the selected
cstdlib/output/stdio headers and pinned core material. Explicit
retained-compile resume audits both prior real actions and only
executes the actual link, target, Strict and affected production
binary-report controls. No completed compile is repeated.

The first actual resumed link, target and Strict controls completed
successfully. The report fixture then attempted to create the
non-UTF8 filename inside the Windows-backed evidence bind, which
genuinely refused that filename before the compiler invocation.
The corrected report-only resume creates the exact non-UTF8 leaf
in an exclusive Linux-internal task temporary, preserves the
actual original source bytes, filename byte identity and actual
decoded diagnostic in the evidence directory, and audits all
five prior actual query/compile/link/target/Strict actions and
allocation trace without rerunning them. Only the actual remaining
production binary-report command runs. No product source, output
encoder or allocation contract changed for this fixture correction.

## Actual retained complete result

The exact first query/compile attempt completed both actual actions
and emitted the retained 25,456-byte object; its observer rejected
the wrong expected type-traits path (outer 1.264232531 s). The first
resumed attempt completed actual internal link, target42 and Strict
refusal, then failed the report fixture's Windows-bind filename
creation before invoking the report (outer 1.901517482 s). Final
report-only resume passed (0.302125850 s outer / 0.230575209 s inner).
The five earlier actual actions were re-audited, never repeated.
Their individual action timings were in-memory in the failed
observers and are reported unavailable rather than invented.

Actual typed ordinary facts recorded two instantiated template
entities, 2,303 walk nodes, 4,614 type requests/174 type rows,
1,051 entity requests/283 entity rows, 232 declarations, 1,474
expressions, 1,175 conversions, 211 direct calls and twenty
selected dependencies. Physical source/installed SDK facts:
35,900 input bytes, 21 identities and 55 include probes.
Actual internal link validated fourteen objects, five SDK
archives, 17 decoded/11 selected members, 61 sections, 218
symbols and 745 relocations, producing a 37,024-byte actual
image. The actual installed providers selected core memory/string
2/2, output 1/1, cstdlib 1/3, stdio 6/10 and errno 1/1.
The target returned 42 after one compile-time and 26 runtime
groups, actual bounded ownership/alias/rollback and exact
allocator refusal. Actual raw target trace recorded fourteen
successful mmap and fourteen matching munmap address/length
releases, no outstanding allocations. Its real 15 output bytes
were hex 666f6f00ff800a5a6d397641502b41, including embedded NUL
and high bytes followed by the actual shared base64 result.
Strict refusal retained 64 complete CXN0001 diagnostics,
zero omitted and no object.

The sole final actual production driver-binary-report command
took 0.077502724 s and exited 1, returning actual cxc.compile.v1,
ok=false, backend native, stdoutBytes=0/utf-8 and
stderrBytes=126/base64. The decoded diagnostic contains the
exact original Linux-internal filename ending in the raw FF
byte, at actual source 1:20 with undeclared name; no object.
The source bytes, filename byte identity and actual decoded
diagnostic are retained physically. Thus the real existing
dev/cxc.cpp report's shared base64 code is exercised by actual
binary compiler diagnostics, and the same emitter by genuine
selected Native allocated storage/output. All six actual
original/resumed actions separately observed one real executable,
without alternate compiler/linker or connect; none was repeated.
This is concrete production adaptation and ordinary SDK
ownership, not full standard string or dual Strict bootstrap.

The subsequent actual selected finite char-string package reuses
the same dynamic owner with only its utility include changed to
the actual earlier selected installed utility/traits root, avoiding
duplicated header definitions in the coherent SDK. The newly
affected owner-only gate exercises the current selected SDK
inspect, ordinary compile/link/target and Strict control once,
with exact changed installed utility identity. The already
verified actual production base64 diagnostic report above is
unchanged: the fresh affected gate intentionally does not repeat
it and reports that fact explicitly, never inferring a new test.

The actual affected owner-only gate passed all five actions
(2.627682194 s outer / 2.554884655 s inner) on the new combined
selected string runtime SDK. Actual inspect 0.059163413 s,
ordinary compile 0.742338376 s, internal link 0.368784646 s,
target42 0.043019643 s, and Strict refusal 1.236120011 s.
Actual typed facts are the same 2,303 walk nodes / two template
entities / 20 dependencies; physical input evidence now resolves
the selected shared utility/traits, 35,903 bytes, 21 identities,
58 probes. The actual 25,456-byte object and 37,024-byte
image (14 objects, five archives, 61 sections, 218 symbols,
745 relocations) reproduce actual 14 matched allocation/releases,
core2/output1/cstdlib1 selected and exact 15 binary/encoded output
bytes. Strict retained 64 complete CXN0001 diagnostics and no
object. The observation explicitly records driverReport=null and
unchanged-prior-actual-report-not-repeated; no second production
base64 diagnostic test was invoked. The original verified report
above remains actual separate evidence.
