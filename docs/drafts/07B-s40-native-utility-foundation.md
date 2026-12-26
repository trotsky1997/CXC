# S40 Native-owned elementary utility and iterator type prerequisite

The actual selected CX vendored nlohmann/json.hpp has substantial
dependence on std::is_same (66 textual mentions), enable_if (27),
declval (77), forward (80), move (107), pair (31) and explicit iterator
traits, tags and traversal operations. The actual existing freestanding
array depends on compare, iterator, type_traits and utility which are
not standalone installed Native headers. The previously accepted
algorithm kernel is retained unchanged. This work contributes the
next concrete, independent owned header closure rather than pretending
that an incomplete std forwarding overlay is a complete standard library.

The dependency-free type_traits_core.hpp owns constant/type identity,
void substitution, enable_if/conditional, same-type, reference and
cv transformations, and reference/const/pointer predicates/transforms.
These are explicit actual class-template specializations and aliases,
not calls into a host standard library. utility_core.hpp owns the
ordinary move and two forward casts, the unevaluated declaration
declval for referenceable types, and a genuine two-element aggregate
pair (not allocator or tuple protocol). Forwarding an rvalue as a
mutable lvalue reference is explicitly rejected. Merely invoking move
does not move an element; the caller selects the subsequent operation.
iterator_core.hpp owns explicit nested iterator traits and actual
object-pointer traits, with input, forward, bidirectional and random
access tag identities. No iterator category inference, proxy/contiguous
or output customization, full standard overload set, or dynamic range
safety is asserted.

The combined focused acceptance fixture uses actual template
specializations/substitutions for 36 compile-time type assertions and
an ordinary Native executable with nine runtime cases: forwarding
value categories/observed effects by overload selection, two distinct
pair instantiations and actual forward cursor versus pointer trait
uses. The producer must report current real typed template instance
facts and all three physically selected headers; the same actual
Native object/ELF linker validates its executable, which must return
42. A separate invalid forward of a temporary as mutable lvalue must
produce a real diagnostic and no object. The original positive
fixture under Strict must refuse unsupported template/reference
proof, without publishing an object. Raw action/process traces,
typed/dependency facts, accepted link and actual refusal diagnostics
and timing are retained. Prior algorithm gates are untouched.

No standard-facing façade or SDK packaging change is made here.
The actual complete required type-trait closure still includes e.g.
integral/enum/array/class categories, traits for convertibility and
constructibility, richer reference/decay semantics, and genuine
iterator adapters; the vendor also needs functional, memory, string,
vector, exceptions, and other independent dependencies. Unsupported
compiler semantics and general Strict proof remain genuine
obstructions. Actual results follow; full S40 remains blocked.

## Actual focused result and retained-raw verification

The initial 1.204618388 s outer combined invocation completed
all five actual actions. Ordinary Native compile exited 0, the
internal linker exited 0, the actual target returned 42 after
the 36 static-assert and nine runtime assertions, the identical
positive file under Strict exited 1 without an object, and the
invalid-forward source exited 1 without an object. The initial
observer then exited 1 because it expected the custom assertion
text; CXC instead reports the real semantic "static assertion
failed" and precise written-token range at utility_core.hpp:20:5–17.
That complete single real report is accepted:false, one diagnostic,
zero omitted, with one location and one range query. The corrected
observer verifies the exact original failing source, semantic error
and physical written source token/range; it does not relax the
rejection. A retained-raw-only replay of all assertions passed
(0.109186519 s audit), with no compiler, linker or target execution.
Original per-action durations were in-memory and not retained by the
failed observer; replay reports them unavailable, not invented timing.

The actual ordinary typed facts recorded four instantiated template
entities, 481 walk nodes, 727 type requests/66 type rows, 176 entity
requests/86 entity rows, 72 declarations, 195 expressions, 168
conversions, 11 direct calls and all three selected header
dependencies. The physical source/header dependency facts recorded
10,408 input bytes, four identities and four include probes. The
actual emitted object was 3,688 bytes; accepted Native internal link
validated two objects, one SDK archive with two decoded/zero selected
members, 15 sections, 21 symbols and 24 relocations, yielding an
8,192-byte executable. Strict retained 64 complete CXN0001 diagnostics
with zero omitted, including a template parameter outside native
basic type substitution; no Strict object was published. Each original
action's raw trace contains exactly one actual execve and no
execveat or connect. Original failed observer output, physical
artifacts, raw diagnostics and replay verdict are preserved separately.
The ordinary prerequisite succeeded, not full Native Strict CX/CXC
self-bootstrap or a complete standard library.
