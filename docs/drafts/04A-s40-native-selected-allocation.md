# S40 actual selected ordinary allocation precursor to memory (draft)

Original CX main now crosses <iosfwd> and <iterator>, and fails
nlohmann/json.hpp:29:2 missing <memory> (actual compile3.455596059 s,
outer3.837759832 s, no artifact). Its create<T> at :20398--20408
allocates raw storage, guards with a unique owner and a captured
deallocation-only deleter, constructs the actual T, then releases
ownership; construction failure must unwind to the guard.
The actual selected character/vector allocator specializations now
use fallible C allocation internally but trap in public allocate
wrappers. The old memory.hpp requires host <memory>/atomic/etc and
its wrapper includes_next. The generated ordinary runtime
dev/src/native/link/runtime_support.cpp:335 explicitly terminates
on exhaustion (no bad_alloc); old sdk/runtime/new.cpp likewise
traps. That cannot implement the allocator's typed failure contract.

C++ draft [allocator.members] https://eel.is/c++draft/allocator.members
and [new.delete] https://eel.is/c++draft/new.delete describe obtaining
storage and typed failure. The selected ordinary Native provider
supplies one actual strong matching scalar/array/sized allocation/
deallocation family for the existing Course and Itanium entrypoints.
All ten actual aliases use the same already selected C malloc/free
provider and normal Native16 alignment; impossible byte extents
return a real std::bad_alloc before requesting storage, actual
null from malloc does likewise, zero byte request normalizes to
one, null release is safe. The strong actual length-failure helper
throws std::bad_array_new_length. Their actual existing ABI
declarations are now shared, with the new provider defining only
the two leaves; selected functional provider remains the sole
actual std::exception and bad_function_call object. No change to
default generated allocator, no generic weak acceptance,
over-aligned/nothrow/new-handler support or Strict heap claim.

Actual prepackage source fixture compiles the real allocation ABI
member and ordinary caller separately, links against the unchanged
current selected C allocator+functional exception provider.
Physical ELF symbol inventory precedes any archive validator.
It exercises all matching allocation/release names, including sized
and cross-family pairs, actual new/delete scalar/array, zero/
nullptr, complete alignment, deterministic impossible-size rejection
without resource exhaustion, actual invalid runtime array count and
typed catch by exact/base with virtual what, recovery. Native
strong selection must be actual (a generated trap would fail
the typed catches). No external compiler/linker or fake failure.
Direct source and actual selected installed proof before public
allocator/traits and unique guard admission; shared_ptr/make_shared
remain separate prerequisites. Full S40 remains blocked.

Initial actual direct provider compile failed (outer1.447720723 s);
complete diagnostic stage lowering, source
sdk/runtime/native_memory_allocation.cpp:39:12 "redefinition of a
function across translation units". No accepted provider/consumer/
link/target; raw /evidence/S40/receipts/allocation-source.
Source inspection identifies exact real canonical symbol identity:
dev/src/lower/symbol_lowering.cpp:2060--2066 maps ordinary Course
replaceable C++ scalar/array allocation/release to
cppgm_builtin_operator_new[_array]/delete[_array]. Explicit C
wrapper definitions at original source39--42 duplicated those
actual definitions. Corrected only the duplicate definitions: one
actual C++ operator body per Course canonical symbol; sized delete
keeps its distinct actual ABI overload. No producer redefinition
waiver, no default synth change, no speculative additional Itanium
unsized aliases; the actual current Course consumer drives scope.
Existing actual fixture exercises all supplied canonical spellings
and sized releases, without weakening exception/ownership checks.
Corrected physical observer checks the actual canonical definitions;
actual provider/link/runtime evidence pending the narrow rerun.

Corrected actual direct source gate PASS5/5 in6.026794456 s
(slower observed host), unchanged current combined Native CXC.
Provider compile831.622766 ms: physical10688-byte ELF64 x86-64
relocatable, accepted complete7 input identities/7912 bytes/14
probes. Actual 36 section headers/44 symbols: 17 strong definitions
(7 real canonical allocation/release/length symbols plus each
existing exception ABI leaf's D0/D1/D2/what/vtable), 11 exact weak
definitions (5 constructors and 6 RTTI/name for bad_alloc,
std::exception and bad_array_new_length), 10 exact undefined
globals to selected malloc/free, existing base and actual EH/RTTI
providers. Actual ten COMDAT groups, four exact constructor
text+relocation groups (one combined C1/C2 signature) and six
exact RTTI name/info rodata groups, expected weak base RTTI can
match the existing functional provider without duplicate strong
base definitions. Actual 152 relocs (136 text,16 rodata). Full
physical symbol/section/group/reloc raw
/evidence/S40/receipts/allocation-source-canonical/allocation.elf.txt.
Selected archive validator must bind this exact narrow member and
known groups/imports, not general COMDAT or arbitrary weak exports.

Actual consumer compile953.317121 ms, physical9160-byte object,
accepted complete5 input identities/8066 bytes/4 probes,
typed485 walk nodes/45 direct calls. Actual internal link
2435.560622 ms, eight objects,534 relocations, seven archives
(19 decoded/4 selected), seven runtime members built including
two EH/one RTTI,16384-byte validated image. Target42 in42.411318 ms
establishes all canonical allocation/release paths and mixed
sized/unsized actual calls use compatible heap; positive 16-byte
alignment, zero/null handling, four typed impossible-size failures
before allocation, actual invalid runtime array count and genuine
length helper catch by exact/base with virtual what, successful
recovery. No physical memory exhaustion or synthetic success.
Same actual Strict source refused rc1 in1164.066018 ms, 64 errors
(62 CXN0001/2 CX1003), three checked source functions, no accepted
ABI/LowIR/machine/object physical proof. Raw complete actual process
observations /evidence/S40/receipts/allocation-source-canonical.
Selected memory packaging and actual allocator/traits + unique
owner are further distinct gates, no generic standard allocation
or full memory/self-bootstrap claim.

## Actual selected installed gate

Corrected assembly physically installed the selected memory archive
in the genuine installed-wait-process-memory-runtime SDK. The initial
private-stage <cstdlib> refusal is retained; the runtime-owned
freestanding_cstdlib.hpp direct include correction changes no allocator
ABI. No direct source overlay or retained object was provided to this
actual installed consumer. Actual installed allocation first pass
4/4 in 5.021322932 s outer: accepted ordinary compile 1.018947411 s,
9160-byte output, 5 inputs and
8066 observed bytes / 11 probes,
0 template instances and 45
typed direct calls. Actual selected memory archive one member decoded
and one selected; internal link accepted and input/image validated
in 1.909909716 s, eight objects, nine archives/21 decoded/five selected
members, 536 input relocations checked and 534 output relocations,
16384-byte executable, 18 runtime member requests, 11 hits/seven
built, two EH and one RTTI member. Actual target returned 42 in
107.558767 ms with typed allocation failure, matching scalar/array/
sized releases and recovery; actual Strict refusal in 1.391025496 s,
64 errors, no validated object, accepted=false. Raw receipt
/evidence/S40/receipts/allocation-installed. No new compiler build
by this consumer, no claimed general new-handler/overaligned/Strict.
