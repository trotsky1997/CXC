# S40 G1 selected actual base memchr API, CP47 isolated draft

Actual original number_literal.cpp CP46 2.392388634 s rc1 at written
526:6..8 std undeclared, real std::memchr bounded apostrophe search.
Current actual selected base libcxrt-minimal.a:string.obj already
defines strong C memchr, implementation sdk/runtime/string.cpp:62:
unsigned-byte first-match scan, null if absent. The current base
string.h/cstring omit its declaration; 23 actual original production
uses across lexer/preprocessor, backend, ABI/LowIR and object reading.
No new provider or duplicate search algorithm.

Expose exact C declaration to C; C++ namespace-scoped C-linkage
declaration uses the same actual physical provider, public overloads
preserve mutable/const returns, std uses those same overloads. No
const-removing cast in C++ callers/wrappers. Existing provider remains
the only implementation and has no allocation or throwing path.
Preserve other existing header declarations and actual SDK counts.
No generic pointer admission or full C string conformance claim.

Genuine scoped test: actual C++ type queries for global/std overload
returns, exhaustive 256 byte values with both unsigned-byte int
conversions and const/mutable calls; negative int, excluded final byte,
zero count valid pointers, true quote after NUL, first match and
actual mutable result write. True invalid const result write refused;
same ordinary fixture Strict remains refused if pointer proof absent.
Physical named C import, unique actual provider member, actual link
and target42 required; source-only two-header overlay uses same
matching SDK and original provider. After selected package installation
only corresponding positive consumer is needed.

C declaration source unit retained but not executed until actual
Native C object route is confirmed and approved; do not claim C gate.
No actual tests yet. Subsequent original number_literal/text_literal
only after genuine memchr direct gate and coherent selected install;
no repeat prior original producers, no S40 completion.

Actual first source-overlay ordinary compile rc1 1.380867472 s, raw
memchr-api-source-cp47, fixture main.cpp4:15..17 written-token semantic
"template-id does not name a function template" at std::is_same_v type
query. Complete diagnostic, no object/link/target. Actual selected
type_traits exports the existing std::is_same class, not _v. Exact
fixture-only correction of all four assertions to std::is_same<...>::value
preserves identical type identity proof. Both product headers and
provider unchanged; no memchr acceptance inferred from this refusal.

Corrected actual source-overlay CP47 direct selected C++ PASS 5/5,
elapsed 3.708788131 s (raw memchr-api-source-class-trait-cp47).
Ordinary compile 0.981546958 s / object2704 B, complete typed445 walk,
56 declarations/163 expressions/141 conversions/13 direct calls,
17 dependency identities15288 B/111 probes, zero diagnostic.
Actual C-linkage provider unresolved typed entity11 2 direct calls;
actual two overload entities12 and16 defined with 3 and8 direct calls.
Physical unique C UND memchr resolves to selected actual base
libcxrt-minimal.a:string.obj strong memchr, one base member selected
(two decoded); no other archive member selected, no provider rebuild.
Actual internal linker 1.045534286 s, 8192 B validated executable,
3 objects/22 checked relocations/13 archives29 members decoded.
Actual target42 0.024167783 s, empty stdout/stderr, passes four known
type assertions, exhaustive512 checks (256 byte values twice), nine
boundary/mutation groups. True const result write negative actual
rc1 0.345464649 s, semantic "assignment to something that is not a modifiable lvalue" at 4:5,
no object. Same source Strict rc1 1.195291048 s, 50
diagnostics, 0 omitted, no accepted object;
no arbitrary pointer Strict admission. No C-mode execution, no general
cstring claim. Prior trait-syntax refusal retained. Matching selected
package positive gate and original literal causal retry remain pending.
Strict first recorded refusal is actual selected type_traits:19:1
(template declaration outside concrete proof); it is the same complete
fixture refusal, not a separate memchr pointer-proof-specific claim.

Actual coherent selected CP47 installed positive-only PASS3/3
2.018122716 s, raw memchr-api-installed-cp47. No source overlay:
compiler 0.913493699 s / object2704 B, actual 17 dependency identities
15512 B/88 probes, typed450 walked nodes/13 direct calls; same
provider/overload entities11/12/16 and 2/3/8 call counts.
Internal link1.025944240 s, image8192 B, 3 objects/22 relocs,
13 archives29 decoded1 selected (actual matching base string.obj),
target42 0.020551020 s; all 4 type assertions/512 exhaustive
byte checks/9 groups passed. No negative repeated.

Actual affected original number_literal ordinary retry now crosses
memchr (raw number-literal-memchr-selected-cp47), one compile
2.336104981 s rc1, no object/link/target. New diagnostic semantic
undeclared name at written571:29..31 inclusive, actual std::strtold.
No text_literal attempt, no complete literal closure or Strict.
Earlier producer objects retained. Incomplete cfloat source correction
and this causal observation remain separate from memchr completion.
