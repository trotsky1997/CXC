# Self-owned callbacks and deque

This development batch adds the freestanding SDK's own std::function and std::deque. Both are header implementations using existing self-owned allocation, shared ownership, invocation and ranges foundations. Public headers/overlays are installed by the existing SDK header installer; no extra runtime translation unit is required.

## Owning std::function

`sdk/runtime/include/cx/function.hpp` implements function<R(Args...)>. The `<functional>` overlay retains invocation, reference wrappers, binders and arithmetic function objects from the SDK foundation while selecting cx's owning function definition.

Each nonempty function owns one decayed callable allocated through the SDK's operator new. A compact operation table invokes, clones and destroys that exact type. There is no small-buffer optimization or alternate host implementation. Copy makes an independent owned callable; move transfers ownership and empties the source; nullptr assignment destroys the old callable. Copy assignment constructs a replacement before releasing the old target.

Invocation follows std::invoke semantics, including function/member pointers and reference_wrapper. A const function wrapper can invoke a mutable target. Void signatures discard a callable result. Null function/member pointers and empty function conversions remain empty. Captured references and reference_wrapper still borrow their referents; owning the callable does not extend those referenced lifetimes.

target<T>() works without RTTI using an exact callable type token, including top-level cv qualification. target_type() is available when compiler RTTI is enabled. Deduction guides cover function pointers and ordinary nonoverloaded callable operator() signatures. Reference-returning wrappers require an actual reference result, conservatively excluding value-to-reference proxy conversions that this implementation cannot establish as safe.

Empty invocation traps in the SDK no-exception profile rather than throwing bad_function_call. Allocation failure follows the SDK allocator policy. Constructing std::function requires a copy-constructible callable; move-only capture ownership is not part of this copyable callback interface.

## Owning std::deque

`sdk/runtime/include/cx/deque.hpp` implements deque<T,allocator<T>>. It uses a circular pointer table and one independently allocated node for each element. Growing or rearranging the pointer table does not move existing element objects, so push_front/push_back preserve existing element references. This is a straightforward functional layout, without a block-layout optimization project.

The runtime interface includes default/count/value/input-range/from_range/initializer-list construction, copy/move/assignment, random access and checked at(), forward/reverse iteration, emplace and push/pop at both ends, middle insertion/emplacement/erase, resize/assign/clear/swap/shrink_to_fit, C++ ranges insertion helpers, comparisons, erase and erase_if.

Elements are constructed directly in their nodes. End emplacement supports an immovable T. Node allocation is guarded until construction succeeds; partially built constructors release completed nodes. Pop, erase, clear and destruction destroy each live node once and release its allocation. The deque itself accepts only the SDK's stateless std::allocator profile.

Iterators carry a shared owner anchor, an absolute sequence position, generation and end-state information. They provide random-access iterator semantics over noncontiguous nodes. Push/insertion invalidates iterators while preserving element references; nonempty pop_front preserves remaining iterators and the prior end; pop_back preserves remaining element iterators while invalidating removed-element/old-end positions.

Swap and move transfer the anchor with its element sequence, allowing iterators to follow the same sequence to the new container. Destruction marks the anchor dead before releasing nodes. An iterator may safely release its anchor after container destruction; dereference or arithmetic through a dead/stale/unrelated iterator traps. Empty access and invalid positions also trap.

The implementation supplies runtime sequence behavior and does not advertise a fully constexpr deque or arbitrary stateful allocator support. Existing ranges::to consumes it through its real from_range/input constructors.

## Standard and module assembly

New public headers:

- `sdk/runtime/include/cx/function.hpp`
- `sdk/runtime/include/cx/deque.hpp`

New overlays: `sdk/libstdcxx/cxlib/functional` and `deque`. `cx/std.hpp` includes deque, and `cx/std.cppm` exports function and deque alongside the existing utilities and containers. Existing cxlibcpp allocation/ownership support services the instantiated templates.

## Source unit entrypoints

Three cases are registered in sdk/tests/run.py:

- `cxlib-function-owned` → `function_owned_unit.cpp`
- `cxlib-deque-owned` → `deque_owned_unit.cpp`
- `cxlib-function-deque-module` → `runtime_function_deque_module_unit.cpp`

Function sources cover independent captured-state copies, moves/reset, empty/null conversions, mutable invocation through const wrappers, reference_wrapper, member functions/data, void and reference results, target access, deduction and move-only rejection. Deque sources cover ring growth, stable element references, valid iterator preservation through pop/swap/move, middle edits, ranges collection, sort, immovable elements, resource counts and iterator-anchor release after owner destruction. The module source consumes both types through import std.

Only functionality and unit-test source were written. No compilation, program/test execution, validation, baseline, cross-review, audit or performance work was performed.
