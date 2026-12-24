# Move-only callbacks and self-owned unordered containers

This development batch adds std::move_only_function and unique-key unordered_map/unordered_set to the freestanding SDK. They are real owning header implementations using the existing allocation, shared ownership, text-view, invocation and ranges support. Standard overlays and import std are wired to these definitions; the public-header installer supplies the new files without a new runtime translation unit.

## move_only_function

`sdk/runtime/include/cx/move_only_function.hpp` implements all twelve nonvolatile combinations of const/no const, unqualified/&/&&, and noexcept(true/false). The owning target is allocated through the SDK operator new and erased behind invoke/destroy operations. Wrapper move transfers ownership and empties the source; copy is deleted.

Unqualified signatures require target invocation on both lvalues and rvalues, then invoke the stored lvalue. Ref-qualified signatures use the corresponding target category; const signatures invoke a const target. Noexcept signatures require nonthrowing invocation. These constraints follow the [C++23 constructor forms](https://en.cppreference.com/cpp/utility/functional/move_only_function/move_only_function).

Callable constructors, in_place_type and initializer-list in-place construction are implemented. An immovable callable can be constructed directly in owned storage. Null function/member pointers and empty move_only_function conversions yield empty wrappers. Void signatures discard returned values; reference signatures require actual reference results to prevent returning a temporary. Swap, assignment, nullptr reset and ADL nullptr comparison are provided.

Empty invocation traps, including noexcept forms. The implementation does not throw bad_function_call. Captured references/reference_wrapper retain normal borrowing requirements. Volatile and C-variadic signatures are not supplied; no target<T>/target_type inspection is added to this move-only interface. The ordinary copyable std::function remains a separate owning interface.

## Unique-key owning nodes

`sdk/runtime/include/cx/unordered_table.hpp` owns buckets and individually allocated value nodes shared by the public map/set wrappers. A node has a cached digest, a bucket-chain link, and iteration-order links. Lookup uses the supplied Hash and Equal; bucket growth relinks nodes and does not move their value objects.

Map exposes pair<const Key,T> so keys remain immutable and mapped values remain writable. Set iterators expose const keys. General emplace constructs a candidate node and disposes it when the key is already present. Map try_emplace performs lookup before construction, so a duplicate key does not construct a mapped value or consume its forwarded arguments. Piecewise node construction supports an immovable mapped T.

Node allocation and value construction have cleanup guards. Erase marks the node's lifetime token dead and destroys/deallocates that node. Clear/destruction release every completed value exactly once. Iterator-held lifetime tokens can outlive the owning container without retaining its values.

## Container interface and iterator lifetime

`unordered_map.hpp` and `unordered_set.hpp` supply ordinary constructors (including input, initializer_list and from_range), copy/move, insert/emplace/hints/ranges, find/contains/count/equal_range, erase/erase_if, clear, swap, allocator/hash/equality observers, bucket/local iteration and load-factor/reserve/rehash operations. Map also supplies operator[], at(), try_emplace and insert_or_assign. Initializer-list assignment preserves the existing hasher, equality predicate and maximum load factor.

Transparent lookup and key erasure participate when both functors declare is_transparent and accept the query. Supplied functors retain the normal requirement that equivalent keys yield the same digest. Default integral keys use the existing SDK scalar hasher; default standard-character string/string_view keys use the new self-owned text-key adapter.

Global and local forward iterators hold an owner anchor, node lifetime token and rehash generation. Insert without rehash preserves existing iterators; erase invalidates the erased node only; rehash invalidates iterators while preserving element addresses. The expected [unordered-container lifetime rules](https://en.cppreference.com/cpp/container/unordered_map) distinguish iterator invalidation from element-reference invalidation.

Swap/move transfer owner anchors with their node sequences. Container destruction marks the anchor dead, and erased-node tokens are cleared before node storage is freed. Dead/stale/unrelated iterator use, invalid local-bucket indices, missing map at(), invalid load factors and excessive requested sizes trap in the no-exception SDK profile. Iteration order is unspecified.

These runtime containers currently accept the SDK's stateless std::allocator profile. Multi-key containers, node-handle extract/merge, arbitrary allocator propagation and complete C++26 constexpr-container support are outside this batch. Other key types require an appropriate supported/user-supplied hasher; no host runtime substitution is introduced by the node implementation.

## Text-key support

`sdk/runtime/include/cx/text_hash.hpp` supplies the standard-character string_view/string adapters needed for ordinary text-key container use. It is included from the self-owned string_view header and uses a simple deterministic code-unit fold with no allocation or locale. Custom-traits views are deliberately not given an adapter that could disagree with their custom equality.

This is ordinary container hasher source support. No file/content hash computation, comparison, verification, benchmark, cryptographic work or hash test was executed.

## Header/module assembly

New public implementation headers:

- `cx/move_only_function.hpp`
- `cx/unordered_table.hpp`
- `cx/unordered_map.hpp`
- `cx/unordered_set.hpp`
- `cx/text_hash.hpp`

The functional overlay selects the move-only wrapper, while new unordered_map/unordered_set overlays select their owning wrappers. cx/std.hpp includes both containers, and cx/std.cppm exports move_only_function, unordered_map and unordered_set. Existing cxlibcpp allocation/ownership support services template instantiations; there is no new cpp archive member.

## Source unit entrypoints

Four cases are registered in sdk/tests/run.py:

- `cxlib-move-only-function-owned` → `move_only_function_owned_unit.cpp`
- `cxlib-unordered-map-owned` → `unordered_map_owned_unit.cpp`
- `cxlib-unordered-set-owned` → `unordered_set_owned_unit.cpp`
- `cxlib-move-unordered-module` → `runtime_move_unordered_module_unit.cpp`

Callback sources cover all supported signature forms, move-only captures, immovable in-place targets, noexcept rejection, reference lifetime rejection, empty conversions, reset and void/reference results. Container sources cover duplicate semantics, collision chains, const set keys, transparent text lookup, default text keys, stateful functor preservation, mapped ownership, immovable values, bucket traversal, reserve/rehash, reference stability, iterator preservation through erase/swap/move, source ranges and module use.

Only implementation and unit-test source was written. No compilation, program/test execution, validation, cross-review, baseline, proof or performance task was performed.
