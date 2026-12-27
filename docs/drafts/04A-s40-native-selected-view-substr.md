# S40 CP47: selected counted string_view substr with genuine exception

Actual original cxfmt_module_imports.cpp advanced from find_first_of to
line40:27-32 gap.substr, 2.217753611 s rc1, no object/link/target.
Raw /evidence/S40/receipts/cxfmt-module-imports-original-selected-search.
Actual formatter computes p=gap.find_last_of then gap.substr(p+1). Selected
native_string_view.hpp already has a genuine checked try_substr with bounded
same-owner view result. Add exact standard substr using it, no duplicate
slice/copy/range implementation. Primary [string.view.ops]
https://eel.is/c++draft/string.view.ops requires clamp by remaining count,
pos==size valid empty, pos>size throws out_of_range. Existing try_substr
failure leaves input and output unchanged and avoids null pointer arithmetic.

The selected actual freestanding stdexcept provider already supplies real
owned out_of_range/logic_error exception class ABI and lifetime. Header-only
selection lacks that archive; keep its existing view usable and implement
one internal [[noreturn]] function in native_stdexcept.cpp throwing the
actual out_of_range with fixed diagnostic text. No conditional class,
compatibility alias, exception stub, host fallback or fail-stop substitute.
Folded valid substring use is possible without the runtime; nonfolded
header-only use requiring typed failure must refuse unresolved provider at
link. Combined-runtime selection explicitly supplies actual provider; no
new header/package count/second archive. Physical direct provider compile,
actual ELF/relocation inventory then exact lane2 existing validator update
only after actual evidence. No generic exception or Strict claim.

Actual 6 constexpr checks, real dynamic valid/clipped/exact/empty/null+zero/
npos and formatter literal set + slice, seven same-owner views, NUL/high
bytes and caller mutation observation. Actual valid target42 zero allocation.
Invalid dynamic pos including zero count on empty triggers typed concrete and
base catches (two), exact message, owner state preserved, mapping/release
balance with only existing exact 1MiB EH arena if material. Standalone
folded actual compile/link/target42, explicit nonfolded separate compile then
actual unresolved-provider link refusal/no object executable, same-source
Strict refusal. No hidden fallback. Matching installed combined positive
only after actual direct/physical package. No repeats or original formatter
retry before matching selected provider.

Isolated source/test/observer/doc prepared; no prior actual execution.

## Actual direct source/provider and standalone boundary gate

First actual full direct gate on matching CP46 installed CXC passed. Raw
/evidence/S40/receipts/view-substr-source. Actual existing provider compile
0.465206533 s, 37088 B ELF and 24 actual inputs, ordinary typed accepted;
readelf -SWsrg 0.019930593 s raw provider-elf.stdout, actual new throwing
helper and out_of_range RTTI. Actual consumer compile 0.766405799 s,
26464 B ELF and 38 actual inputs. Combined internal cxclinker link
0.298310944 s, 10 objects/1190 relocations, validated 32880 B executable;
old stdexcept archive not selected (actual new provider object supplied).
Valid target42 0.014999261 s, seven same-owner views, actual caller mutation,
zero mmap/munmap/brk. Throwing target42 0.024276318 s, 2 actual typed catches
with exact diagnostic and unchanged original view, 4 mappings/4 releases,
zero outstanding. No EH arena assumed. Direct real selected header-only
flags on the same actual installed SDK: folded compile 0.325635883 s,
2416 B object/11 inputs, internal link 0.105107533 s, 2 objects/9 relocations,
8192 B validated image, no stdexcept archive, target42 0.014457960 s.
Nonfolded compile 0.337056885 s, 3960 B object/11 inputs, actual unresolved
throw_view_substr_out_of_range link refusal rc1 0.071192820 s, no executable.
Same-source Strict refusal rc1 1.179236600 s, no object. Exact real physical
provider evidence supplied lane2; matching package validation only after
actual narrow validator update, no repeated provider compile by this lane.

## Actual matching installed positive and original formatter frontier

After actual exact stdexcept archive controls 6/6, matching installed
selected view substr combined consumer passed actual 4/4 (no direct provider
or header-only/Strict repetitions). Raw /evidence/S40/receipts/view-substr-installed.
Actual consumer compile 1.177114662 s, 26464 B ELF/38 actual inputs. Internal
link 0.277349912 s, 10 objects/1190 relocations, 32880 B validated image;
actual installed stdexcept archive member selected=1. Valid target42
0.024989617 s, seven owner identities, mutation seen, zero allocations.
Throwing target42 0.043893240 s, two typed catches, 4 mappings/4 releases,
zero outstanding. No cross-run performance comparison.

One actual ordinary original formatter causal retry advanced line40 substr
to cxfmt_module_imports.cpp:42:12-14 std::string(tail), no viable function
for call. Actual compile 2.220918973 s rc1, one Native compile, no object,
link or target. Raw /evidence/S40/receipts/cxfmt-module-imports-original-selected-substr.
No accepted actual original formatter or Native Strict self-bootstrap claim.
