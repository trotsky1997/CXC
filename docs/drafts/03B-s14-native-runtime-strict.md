# 03B S14: Native runtime contracts, exception query safety and TLS image facts

This is a bounded addition to the existing Native Strict proof, not a
general C++ exception or shared-library/thread safety guarantee. Previously
proved scalar types, lexical borrow, actual CFG initialization, fixed
scalar-field object lifetimes, actual ABI/MIR and machine/ELF facts remain
mandatory. Ordinary Native runtime functionality is tested separately; an
ordinary successfully executed exception or TLS example is not a general
Strict proof.

## Actual typed runtime source closure

The Native source checker observes each concrete checked runtime-capable
function definition and each matched selected direct runtime call outside
constant/immediate evaluation. The selected callee still needs the same
actual body/identity/argument/result/cycle/initialization checks. An explicit
non-throwing specification is counted only from a concrete actual resolved
FunctionEntity exception fact, not the spelling of `noexcept`; its body
is independently checked. A declaration with a non-throwing contract is
not permission to call an unproved external helper or to let a throw
terminate the process. Unknown pending/dynamic exception specifications,
actual throw/try runtime regions, nontrivial destruction, thread-local
lifetimes and RTTI operations are outside this Strict profile. They fail
closed; ordinary Native EH/TLS/RTTI coverage remains separately measurable.

The actual C++ `noexcept(expr)` query is admitted when Native semantic
analysis has already published its typed Boolean prvalue and folded 0/1
fact for the actual typed unevaluated operand. It is not evaluated at
runtime, creates no runtime call edge, and need not demand a definition
for a declaration mentioned solely in that query. The actual lowering
materializes the published scalar value. A false query is also a legal
safe Boolean value; it is not a failed exception contract by itself.
Counters `runtimeFunctionChecks`, `runtimeCallChecks`,
`noexceptFunctionChecks`, `noexceptExpressionChecks` observe actual
source facts/checks (not emitted body counts, which are checked separately
during lowering); report acceptance still requires actual physical closure.
No runtime class-name or helper whitelist substitutes for these facts.

## Native TLS model and image verification

The true static Linux x86-64 initial-thread TLS model uses actual
SHF_TLS PROGBITS/NOBITS section identities and STT_TLS symbols decoded
from relocatable input. The model distinguishes initialized template bytes,
zero-filled TLS storage, and actual unresolved TLS symbol declarations;
defined TLS symbols must have actual TLS sections and ordinary object
symbols cannot alias TLS storage through an inconsistent model. Only
actual TLS relocation forms target TLS symbols. TPOFF32 uses the linker's
dedicated checked signed per-thread offset path (never the generic
absolute-address computation). GOTTPOFF uses its actual selected GOT slot
and checked PC-relative field width. Other architecture TLS behavior
remains explicitly outside this Linux x86-64 scope.

The actual serialized ELF program-header reader now validates a PT_TLS
template descriptor in the real RW LOAD, separate from the initial
thread's runtime storage: exact file/memory sizes, actual alignment,
corresponding virtual address/file offset, fully contained initialized
bytes (including a zero tail), bounded memory extent, and read-only
template header. The TLS header is an actual template view, not an
additional writable/executable load. The preexisting RX/R/RW,
nonoverlap, exact entry/file extent, and non-executable stack checks
remain. The true Native runtime/selector/linker owns actual initial-thread
allocation, FS-base initialization and template copy; this helper
validates the actual model and output rather than inventing thread
behavior. No general pthread/custom-startup or multi-thread proof.

## Actual tests

Direct typed unit and actual Native Strict CLI extend inherited S12
source/ABI tests with actual resolved noexcept function/call, true/false
unevaluated query, and precise negative throw, unproved handler,
local/global TLS, unproved external noexcept and runtime RTTI source.
The accepted program must compile to actual ABI/machine-checked ELF,
separately link internally, and return 42. Negative tests compile only;
they cannot publish output or run. The exact real object and link-header
unit extends the S13 validator with genuine TLS section/symbol
encoder/decoder roundtrip, unresolved symbol, matching TLS relocation
width/range, and valid/invalid in-memory PT_TLS template checks. No
invalid image is published or executed. Actual first shared S14 compiler build reached the owner linker TU,
which initially failed on an unqualified SymbolType namespace (19,676.155
ms). The corrected necessary single-TU resume actually linked CXC and
cppgm, exit 0, 5,936.536 ms. This recorded build issue is not a
runtime acceptance failure.

- Exact direct typed unit 163/163 passed, wall 6.452 s. The first run
  observed 151/151: eight new S14 cases passed, but the published
  previous unit source had omitted 12 already-tested S12 ABI direct
  cases. Restored precisely the nine earlier typed cases and three
  earlier parser-convention rejects without changing product code or
  expected outcomes, then linked only the standalone unit against the
  existing exact CXC objects and ran 163/163.
- Actual public Native Strict 171/171 passed, wall 3.490 s:
  60 genuine ELF/internal links/executions, 87 Strict negative cases
  and 24 frontend/route negatives. The new actual noexcept-call and
  true/false-query executables both returned 42. Actual source counter
  tuple (runtime functions, runtime calls, noexcept functions, noexcept
  expressions) was (2,1,1,1) and (1,0,0,2), respectively. No external
  call was emitted from the unevaluated declaration-only query.
- Exact new compile-only negative diagnostic sites: throw and unproved
  catch 2:5, local TLS 2:5 and global TLS 1:1, external noexcept call
  3:12, runtime RTTI 3:5. All CXN0001 unsupported with real source
  facts, no object or executable, no execution. The throw in a declared
  noexcept definition still rejects, despite the observed contract.
- Extended actual native object/link validation direct unit 69/69,
  wall 4.281 s, including actual TLS ELF model encode/decode and exact
  initialized/zero-filled section/symbol fact counts, unresolved TLS,
  actual matching relocation kinds and contained PT_TLS template
  headers. All invalid model/header cases stayed in memory.
- Inherited actual S13 separate link transaction 7/7, wall 0.072 s:
  prior Native Strict object actual checked ELF link/run42 remains
  valid; ordinary nontext/missing process entries still reject without
  creating or replacing output. No unrelated test/build performed.

References:
[C++ unevaluated noexcept](https://eel.is/c++draft/expr.unary.noexcept),
[exception specifications](https://eel.is/c++draft/except.spec),
[Itanium C++ ABI exception handling](https://itanium-cxx-abi.github.io/cxx-abi/abi-eh.html),
[Itanium C++ ABI RTTI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#rtti),
[ELF gABI program headers](https://gabi.xinuos.com/v42/elf/07-pheader.html),
[AMD64 psABI TLS/relocations](https://gitlab.com/x86-psABIs/x86-64-ABI/-/jobs/artifacts/master/raw/x86-64-ABI/abi.pdf?job=build).
