# Self-owned string views, expected and integer charconv

This batch supplies the freestanding SDK's own basic_string_view and expected/unexpected templates and moves the existing integer charconv implementation into a public runtime header. Ordinary `<string_view>`, `<expected>`, `<charconv>` and `import std` remain the consumer paths. The existing std aggregation already includes/exports these names; the new overlays select the self-owned definitions. These are header-only components installed by the existing public-header/overlay installer, with no new runtime translation unit to add to a native archive.

## Borrowed text

`sdk/runtime/include/cx/string_view.hpp` contains basic_string_view<Char,Traits> and char/wchar_t/char8_t/char16_t/char32_t aliases and sv literals. It borrows a pointer/count and performs no allocation or lifetime extension.

Operations include pointer/count and C-string construction, contiguous iterator/sentinel construction, explicit contiguous sized-range construction, forward/reverse iteration, copy, substr, remove_prefix/remove_suffix, compare and ordering, starts_with/ends_with/contains, and every standard find/rfind/of/not_of character and sequence overload.

Search and comparison honor the supplied character traits and preserve embedded NUL when a length is supplied. Empty default views avoid null-pointer arithmetic and do not pass null to traits operations for a zero-length comparison/copy. Copy does not append a terminator. A nullptr-only constructor is deleted; invalid nonempty null storage, positions, removals, and access trap in the SDK profile.

The view exposes ranges enable_view and enable_borrowed_range. A view into a string or another owning range becomes invalid when its owner invalidates that storage. Standard ostream insertion remains a template interface, while the SDK's normal print/format consumers continue to use their self-owned implementations.

## Expected owns one value or error

`sdk/runtime/include/cx/expected.hpp` implements unexpected<E>, unexpect, expected<T,E>, and the possibly-cv-void specialization. It uses its own union and state flag; it does not wrap variant. The [standard expected contract](https://www.cppreference.com/cpp/utility/expected) requires a value or error state rather than a valueless state.

Constructors support value/error in-place and initializer-list forms, unexpected conversion, converting expected values/errors, and constrained copy/move. Wrong value or error access traps in the freestanding no-exception profile; throwing bad_expected_access is outside this implementation.

Assignment between value/error states selects a nonthrowing construction, a newly constructed temporary with nonthrowing move, or a saved previous object with restoration when exceptions are enabled. State is committed after construction succeeds. The disabled-exception branch contains no try/catch or throw syntax. Trivial payloads retain the corresponding trivial special members; unsupported assignments are deleted.

Emplace participates only for nonthrowing value construction, as required by the [standard emplace interface](https://en.cppreference.com/cpp/utility/expected/emplace). It destroys the active member and constructs the new value without introducing an observable empty state. Void success owns no T object and destroys an error when emplaced back to success.

Swap handles equal and mixed states using the payload's move/swap constraints and maintains one live member per object. The ordinary interface includes ref-qualified value/error and pointer/dereference access, has_value/has_error, value_or/error_or, comparisons, unexpected equality, and rebind.

All four reference categories are provided for and_then, or_else, transform, and transform_error. Value-void and transformed-void results are supported. Invocation follows the supplied callable category, including member pointers. Transform constructs its result directly, permitting an immovable value or error result. Payload allocation remains the payload's choice; expected itself performs none.

## Public integer conversion

`sdk/runtime/include/cx/charconv_integer.hpp` now owns the existing constexpr integer to_chars/from_chars engine, result types, chars_format flags, digit decoding and standard integer constraints. `<charconv>` selects this header and then the existing decimal.hpp floating conversion implementation. Hosted selection uses include_next rather than the old unconditional hosted rejection.

Integer formatting supports bases 2..36, signed minima, lowercase output digits, explicit output bounds, and no terminator. A short output reports value_too_large and the supplied end. Parsing consumes no whitespace or leading plus and treats 0x as ordinary digits rather than a prefix. It accepts case-insensitive alphabetic digits, consumes all valid digits following overflow, leaves the destination unchanged on invalid/range failure, and returns the first unconsumed byte.

The negative signed-minimum path assigns numeric_limits<I>::min() explicitly instead of relying on conversion of an out-of-range unsigned magnitude. Unsigned parsing rejects a minus sign. Empty input and output ranges, including equal null endpoints, return their standard errors without pointer subtraction/dereference. Invalid bases remain a trapped precondition. Conversion uses fixed local storage, performs no allocation, and does not alter errno.

The floating parser/formatter remains connected through the ordinary charconv overlay. Direct inclusion of charconv_integer.hpp intentionally supplies integer facilities without pulling in the floating engine.

## Source cases

Four new cases in sdk/tests/run.py:

- `cxlib-string-view-owned` → `string_view_owned_unit.cpp`
- `cxlib-expected-owned` → `expected_owned_unit.cpp`
- `cxlib-charconv-integer-owned` → `integer_charconv_unit.cpp`
- `cxlib-text-expected-module` → `runtime_text_expected_module_unit.cpp`

Source coverage includes empty and binary views, custom traits, every search family, copies without termination, range/literal/string/format consumption; expected live-object counts, equal value/error types, move-only and immovable values/errors, bool conversion, void operations, initializer lists, monadic branches and nonthrowing-emplace constraints; all integer bases and fundamental integer widths, signed minima, overflowing valid-digit consumption, unchanged destinations, short/empty buffers, signs/prefixes, constexpr use and errno preservation. The module example combines integer parsing, expected errors, view slicing and formatting through import std.

Only implementation and unit-test source was written. No compilation, program/test execution, hash work, validation, baseline, cross-review, audit, theory proof, or performance task was performed.
