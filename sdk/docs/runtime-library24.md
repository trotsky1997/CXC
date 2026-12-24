# Native library component entry points

The freestanding SDK exposes the following components through their ordinary
standard headers, `cx/std.hpp`, and `import std`. Hosted standard headers retain
`include_next` and select the hosted implementation. All components below are
header-only and use the existing runtime header installation path.

* `<any>` owns a separately allocated copyable object, supports copy/move,
  in-place construction, assignment, reset, swap and pointer/value/reference
  `any_cast`. Pointer casts return null on a mismatch. Value casts throw the
  native `bad_any_cast` when exceptions are enabled and call `terminate` in the
  no-exceptions profile. In-place replacement clears the old object before
  construction; failed construction leaves the `any` empty. RTTI-free builds
  use a per-type token; `type()` is available only with RTTI.
* `<spanstream>` provides char and wchar_t `spanbuf`, `ispanstream`,
  `ospanstream`, and `spanstream`, including bounded short IO, seeking within
  the borrowed span, replacing the span, swapping and moving stream state.
  No operation grows the storage. Output `span()` ends at the current put
  position, and seeking from end uses the supplied storage length. Input-only
  wrappers accept const storage, expose a const span and disable output even
  when the caller supplies the `out` bit. They do not own the storage.
* `<bit>` uses the compiler bit-cast intrinsic and native constexpr unsigned
  integer operations for counts, rotations, single-bit predicates, width,
  floor, ceil and byte swapping. Negative rotation counts, including INT_MIN,
  are reduced modulo the type width without negating INT_MIN. A nonrepresentable
  `bit_ceil` result violates the standard precondition and traps before shifting.
* `<format>` and `<print>` share the existing native parser, UTF-8 width rules
  and decimal conversion code. They support narrow text, bool, char, integers,
  void/null pointers and float/double, explicit or automatic indexing, dynamic
  width/precision, padding/alignment, and bounded `format_to_n` output. Literal
  format strings are parsed during constant evaluation. `runtime_format(view)`
  opts into borrowed dynamic patterns. Invalid dynamic patterns and arguments
  throw the native owning-message `format_error` when exceptions are enabled,
  or terminate in the no-exceptions profile. The native `format_error` derives
  from the owning native `runtime_error`; custom formatter specializations,
  erased `vformat` arguments and wide formatting remain outside this subset.
  Native locale overloads and the numeric/bool `L` flag are connected as
  described in runtime-locale.md.
* `<linalg>` exposes sequential mdspan copy, scale, add, dot, matrix-vector
  product and matrix product through `std::linalg`. They honor logical indexing
  and the actual mdspan layout/accessor, including left/right/strided storage.
  Shape errors terminate before writing output. Exact in-place elementwise
  operations work; other overlap and product/output aliasing are preconditions.
  `cx::linalg` additionally retains its scalar `vector_sum_of_squares` helper;
  that helper is not exported as the differently shaped standard result API.
  Execution policies, conjugation wrappers and scaled-norm result types remain
  later work, and the full linalg feature macro is not claimed.
* `<hive>` owns blocks of aligned object slots and a linked occupied sequence.
  Element iterators/references survive insertion, reserve and erasure of other
  elements. Iterators are bidirectional; moving or swapping a container preserves
  iterators to its live elements. Construction publishes an occupied slot only
  after T is constructed. Copy construction stages ownership so exceptions free
  all completed elements. Emplacement supports immovable elements. This initial
  subset includes range/initializer-list construction, copy/move, insertion,
  erasure, reserve, clear, size/capacity and swap with `std::allocator` and noexcept
  element destruction. Block limits/reshape, splice, sort/unique and custom
  allocators remain later work. Erased/end/foreign iterator misuse is outside
  the iterator preconditions; past-the-end iterators need reacquiring after
  move or swap.
* `<numbers>` supplies the thirteen C++20 named constants and their float,
  double and long-double variable templates. The std module exports every
  supplied name. Constants use long-double literals converted to the target
  floating type; this does not add a long-double runtime arithmetic ABI.

Source tests are `sdk/tests/{any,spanstream,bit,format,linalg,hive,numbers}_owned_unit.cpp`,
`sdk/tests/special/runtime_library24_module_unit.cpp` and
`sdk/tests/special/library24_error_guards.cpp`. `sdk/tests/run.py` has explicit
native registrations for them, including the no-exceptions/RTTI-free paths.
Exception-enabled cases are also present conditionally in the relevant source.
This batch delivered implementation and test sources only; no build or test
execution was performed.
