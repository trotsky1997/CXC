# S40 G1 CP73: actual imaginary aggregate diagnostic context

CP72 actual sole original CX entry, raw
/evidence/S40/receipts/cx-entry-selected-g1-cp72-vector-incomplete,
rc1 3.837274625s, one complete semantic diagnostic / zero omitted,
selected type_traits27:73..90 __is_constructible(T,Args...), hard
"Native parenthesized aggregate requires 1 to 64 flat arithmetic
fields". No object/link/target. The real header include chain
linked_container -> forward_list -> json.hpp173 is not the
instantiation. Actual target/argument identity unavailable.

The existing analyzer_traits.cpp trait_constructible performs actual
synthetic declval typed initialization under SoftSubstitution and
unevaluated_, invoking initialize_object(..., true).
analyzer_construction.cpp parenthesized_aggregate selects the actual
aggregate route and initialize_flat_parenthesized_aggregate rejects
union, bases, dynamic, zero or >64 members before the existing
excess-arity soft refusal. This hard unsupported result is not a
false result or a general C++ aggregate semantics claim.

Exact diagnostic-only change on this first hard shape check: only
existing synthetic Declval operands with actual facts in soft and
unevaluated context gain one semantic note at the unchanged
primary location. Actual target type identity, class category,
member/argument counts and actual condition reasons, requested
argument types, expression types and value categories are read from
existing facts (up to eight arguments; explicit omitted count).
No instantiation/recomputation/layout/demand or new proof. Existing
bounded type display reused with separate diagnostic budget;
qualified identity unavailable explicitly marked, never guessed.
No change to prior static assertion display or ordinary runtime
aggregate gate, no unsupported-to-false conversion, no runtime
lowering/Strict widening. Type-only display bounds 128 nodes,
depth16, 16 class/pack args,1024 bytes/type; fallback actual
kind/cv and linked entity name/template count where available.

Planned matching actual gate (not yet run): reuse existing
flat aggregate positive source, actual internal link/target42;
existing bound65 trait refusal + actual 65 members/one int xvalue
note, new empty specialized trait refusal + two actual requested
reference types/categories, ordinary empty aggregate refusal
retains primary and no new note. Real diagnostic facts, strace
exec identity/no external fallback, no refusal object. No full
old gate replay. One original main causal selected actual probe
after focused gate; only actual note may establish source owner
and precise next required semantic rule. No broad aggregate/SDK/
Native Strict/selfhost claim.

## CP73 measured matching diagnostic and sole original

Actual matching installed CP73 constructor-trait-context runtime,
raw /evidence/S40/receipts/native-aggregate-trait-context,
all 6/6. Existing flat actual compile .124312564s object2160B,
internal link .172607353s 2obj17reloc/image8192B,
target42 .016446795s. Existing bound65 actual rc1 .106740126s,
primary unchanged, actual note target Large/struct/65 members/
one int xvalue/over-64-members. Actual empty specialized trait
rc1 .102709564s, primary unchanged, actual note
probe::Empty<unsigned long>/struct/0 members/2 args/zero-members,
const int& requested and const int lvalue expression,
double&& requested and double xvalue expression. Actual ordinary
empty rc1 .102463859s one unchanged primary, no note. All refused
no object, complete diagnostics. Actual exec trace 4088B.
Sole original raw /evidence/S40/receipts/
cx-entry-selected-g1-cp73-trait-context, actual rc1 4.350029450s,
same primary selected type_traits27:73..90, now 2 complete
diagnostics / zero omitted. Exact actual note identifies
nlohmann::detail::identity_tag<std::initializer_list<
nlohmann::detail::json_ref<nlohmann::basic_json<std::map,
std::vector,std::basic_string<char,std::char_traits<char>,
std::allocator<char>>,bool,long,unsigned long,double,
std::allocator,nlohmann::adl_serializer,
std::vector<unsigned char,std::allocator<unsigned char>>,void>>>>;
struct, memberCount0, argumentCount1, unsupportedShape zero-members;
actual requested and expression std::basic_string<char,
std::char_traits<char>,std::allocator<char>>, xvalue.
Exact identity_tag declaration third_party/include/nlohmann/json.hpp4781.
No object/link/target. No semantic change; actual cause is now
identified, real next language rule needs separate proof.
