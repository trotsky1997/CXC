# CP56 actual static assertion instantiation context (diagnostic only)

Actual original CX source reached the selected vector static assertion
but its prior primary diagnostic contained no selected concrete type.
A separate uninstantiated candidate did not establish a reproducer.
Do not infer that the actual rejected argument is bool. Add only an
owned context note to an actual failed class-member static_assert when
the current real ClassInstantiation frame owns the exact scope and
the actual cloned declaration is present with a distinct original
static_assert identity. No semantic resolution, instantiation, source
acceptance, primary code/message/location/range or Strict change. For
all other errors, existing behavior remains.

The note uses true selected canonical class specialization identity
and the existing native pretty formatter, only after bounded recursive
validation of its actual scope/type traversal (48 nodes, depth8, up to
8 arguments/pack, bounded 64-byte names, 1024-byte rendered maximum).
Unsupported argument or scope shape produces explicit qualified-
arguments-unavailable, never a guessed or truncated type. The note
has existing semantic note severity/schema and same actual written
location/range as the preserved primary error; it does not claim
the unknown instantiation-use location.

Actual focused ordinary diagnostic controls: instantiated bool and
non-bool qualified class payload (two actual notes); unsupported
array argument produces explicit unavailable; non-template
static_assert retains one unmodified primary error/no note. A
successful dependent class compiles without diagnostics. Each actual
failed source produces no object/link/target. This is not a solution
to the real original CX source, which must be checked once with a
matching candidate only after the focused actual diagnostic passes.

## CP56 matching actual focused and original-source results

Actual coherent maintenance 187 CXX+link 91.191560879 s,
36,432,440B compiler; all three configuration stamps unchanged.
Matching selected SDK .691341774 s / 37,106,039B. All five focused
actual observations in `native-static-assert-context` pass:
instantiated bool rc1 .062180810 s preserves error 4:5 and actual
note selected::Rejected<bool>; qualified class rc1 .073847812 s
preserves error 5:5 and note selected::Rejected<model::Payload>;
array argument unavailable rc1 .059497663 s preserves error 4:5
and explicit qualified arguments unavailable; non-template rc1
.059343872 s preserves original error 2:1 with no note; valid
dependent actual compile rc0 .079352609 s, 576B object, no
diagnostics. Actual prior errors/ranges and new notes were verified
in the existing structured schema. No failed object/link/target.

An independent actual original CX main selected compile once
(4.042882712 s, actual rc1) in
`cx-entry-selected-g1-cp56-static-assert-context` now confirms the
real selected type: primary error remains native_vector.hpp382:5
static assertion failed, separate actual note at that same selected
system-header location: std::vector<bool, std::allocator<bool>>.
This is a measured source dependency, not a guessed candidate.
No original object/link/target, no product acceptance or semantic
authorization change. The diagnostic enhancement is complete only
within this bounded class instantiation context scope.
