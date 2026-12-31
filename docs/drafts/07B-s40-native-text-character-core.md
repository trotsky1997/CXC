# S40 actual shared text hash and ordinary char-traits prerequisite

The actual nlohmann vendor uses std::hash<string_t> for its string
and object-key cases at 6346 and 6365, in addition to the already
proved scalar/floating hash prerequisites. Existing actual
sdk/runtime/include/cx/text_hash.hpp implements its deterministic
code-unit fold result = result * 131 + unsigned codeunit, but is
coupled to host-derived bits/functional_hash.h, bits/char_traits.h
and make_unsigned. Its actual owning string.hpp uses vector and
string_view, whose own code needs allocator/traits/compare/concepts/
iterator facilities not yet in the minimal selected SDK. This
step extracts and reuses the actual hash operation rather than
inventing a competing hash or a fake standard string.

The new shared text_hash_core.hpp owns the identical explicit-
length fold over a valid caller-provided code-unit range.
Existing text_hash.hpp delegates its same generic adapter to
the one shared fold, with the same actual make_unsigned type;
the earlier std string/view adapters are not independently
admitted into this selected SDK by this change. The independent
char byte entry converts each char to unsigned char, includes
embedded NUL and all high-bit bytes, uses unsigned size_t modular
arithmetic and never assumes a C string or locale. It is not
cryptographic, no collision-resistance promise.

The new char_traits_core.hpp provides real narrow ordinary char
primitives needed by future owning strings: equality and unsigned
byte ordering, compare/value conversion/EOF, C-string length,
explicit extent find, single-byte and range assignment, nonoverlap
copy and overlap-safe move. Bulk operations use the actual pinned
Native SDK memcpy/memmove/memset/memcmp/strlen implementations
through genuine cstring; no host C library or arbitrary pointer
safety claim. Valid caller storage, lengths and NUL termination
where required remain ordinary preconditions; zero extent is
handled without accessing any pointer. No stream state, complete
std::char_traits/constexpr bulk operation promise, allocator or
standard string ownership is provided.

The actual focused fixture needs six compile-time elementary type/
value assertions and sixteen runtime check groups: embedded NUL
length versus explicit count, first matches and absence, unsigned
high-bit ordering, actual copy destination/sentinels, actual
memmove overlap both directions, zero extent, range/single assign,
EOF and conversion, shared expected exact narrow/wider folds,
all 256 byte values with actual size_t wrap, and equal separate
text bytes' equal hash. Raw actual dependency and link proof must
show both real selected core runtime members (memory and string),
not a declaration-only or host operation. Real ordinary Native
compiler object/internal link/target42 plus identical positive
Strict refusal and no object. No standard-facing header, SDK
profile, prior unrelated tests or full product acceptance.

## Actual focused result

The first exact four-action gate passed (1.476313622 s outer /
1.401090589 s inner). Actual ordinary Native compile
(0.444046192 s) produced 8,952 object bytes and actual typed
facts: two instantiated entities, 910 walk nodes, 1,942 type
requests/69 type rows, 302 entity requests/107 entity rows,
75 declarations, 609 expressions, 538 conversions, 55 direct
calls and eight dependencies. Physical input evidence recorded
15,172 bytes, nine identities and 17 include probes. Actual
internal link (0.178414746 s) validated four objects, one SDK
archive, both decoded and both actual selected core members
(memory and string), 25 sections, 44 symbols and 72 relocations,
producing a 12,288-byte image. The genuine target returned 42
(0.014263360 s), checking six compile-time assertions, sixteen
runtime groups, embedded NUL/high-bit bytes, both overlap
directions and exact fold including all 256 byte values. This
is physical linked provider work, not declarations alone.

The same exact positive source under Strict exited 1
(0.679696370 s) with 64 complete CXN0001 diagnostics, zero omitted
and no object. Each actual action had one observed execve, no
alternate compiler or linker or network connect. No action was
repeated. The actual old std-facing text adapter remains subject
to its other real header dependencies; this proves the shared
ordinary character/fold prerequisite, not full string ownership
or standard-library/vendor/Strict product acceptance.
