# Ordinary Native front-end and SDK checks

## Production coverage

The first Linux x86-64 SDK6d run compiled 122 of the 156 original front-end
translation units in the selected CXC source list. This included all ten lexer
units, 17 of 23 syntax units and 95 of 123 semantic units. The run used
C++29, CPU lowering, the freestanding runtime, disabled host includes,
`-O0` and `-fno-strict-aliasing`. Later focused runs use separate output
directories. A successful object proves compilation of that translation
unit. A linked fixture proves the exercised operations only.

The current checks use the actual installed driver, diagnostic facts,
dependency identities, ELF object headers and internal linker proofs.
The following commands assume a matching installed SDK and fresh output
directories. Omit `--installed` for a source-header run against a compatible
base SDK. Use `--runner` for a target execution wrapper with the same paths.

```sh
python3 dev/tests/native_s40_frontend_primitives_cli.py --compiler "$SDK/bin/cxc" --directory "$OUT/primitives" --installed
python3 dev/tests/native_s40_frontend_math_cli.py --compiler "$SDK/bin/cxc" --directory "$OUT/math" --installed
python3 dev/tests/native_s40_expected_owner_cli.py --compiler "$SDK/bin/cxc" --directory "$OUT/expected" --cx-root "$CX" --installed
```

## Algorithms, order and lifetime

The primitives check compiles 18 production syntax and semantic sources
and runs eight independent images. The range tests check every pivot of
short forward ranges, duplicate minima and maxima, stable ordering,
empty pointer ranges, typed pointer comparisons and transfers of move-only
elements. The selected move iterator wraps a pointer. It yields a qualified
xvalue when dereferenced. Vector range insertion uses the existing staged
element owner. Ordinary iterator validity and range preconditions still
apply. Stable partition rotates the rejected prefix of one subrange past
the accepted prefix of the other. Stable sorting reuses the bounded
in-place merge for adjacent runs. List extrema take a copy of the first
equivalent extremum. Heap construction and sorting share the bottom-up
sift. A separate image exercises ranges algorithms with linked cursors,
member projections and borrowed ranges. Returning a temporary owner
produces a dangling marker where an iterator would otherwise escape.
Const sorting, dereferencing this marker and a pointer without an end
remain negative controls.

The C-locale tests cover EOF and all byte values. Search preserves the
qualification of the source and respects the first terminating NUL.
Typed object and void pointer order uses the flat Linux x86-64 address
representation. The negative tests reject function pointer order,
transparent pointer order, borrowing a temporary pair, a potentially
throwing exchange and a mutable-only spelling callback. The spelling
callback and existing parser callback share the same typed lifetime
owner and retain distinct invocation signatures.

## Floating operations

The full runtime uses the actual basic math, scaling, square root and
round-to-even providers for float and double. The x87 path reads and
writes ten meaningful bytes. Scaling handles gradual underflow, complete
significand shifts, the carry to the least normal value and signed zero.
The selected process uses the default nearest-even rounding mode.
Changing the floating-point environment is outside this check.

The test exercises exponent limits, ties, infinities, NaNs, error codes,
subnormals and a precision-sensitive x87 input. It covers the corrections
to the binary32 exponent mask and the truncation of subnormal values.
SDK6f installed headers and archives linked this image with the internal
linker and it returned 42. The separate six production objects include
the binary128 host conversion, constant interpreter and scalar folder.

## Owning results

The public `<expected>` in the exception-enabled memory profile adds typed
owning alternatives. It keeps the existing small trivial primary, its void
specialization and the direct `<cx/native_expected_primary.hpp>` dispatch
interface. The owning path requires unqualified non-array objects,
alignment through 16, nonthrowing move construction and nonthrowing
destruction. Copy and assignment depend on the corresponding operations.
A change of alternative stages a potentially throwing copy before releasing
the active member. Same-alternative assignment uses that member's own
exception guarantee. The old no-exception profile continues to reject the
nontrivial fixture.

The owner test links a provider and consumer separately. It checks
move-only elements, large errors, a void success, self-assignment,
failed construction, failed assignment and destruction counts. With a
CX checkout it also links the original `support/cx/tensor/layout.cpp` and
checks the layout and byte count for a 2 by 3 by 4 tensor, zero extent,
overflow and excessive rank. Both initial images returned 42 using SDK6f with
the new public wrapper and owner header projected from source. A subsequent SDK6k run also returned 42 from a third image that
exercises checked access through a separate translation unit. An
unsuccessful access throws the typed error. The test observes copied
and moved payloads, a base catch, and the void specialization. Seven
negative controls cover unsupported lifetimes, checked access with a
noncopyable error, the limited trivial profile and disabled exceptions.

In the 60 CX translation units initially blocked by the expected
alternative checks on SDK6e, the SDK6f source projection produced 34
ELF objects. A separate projection of pointer move iterators, pair
deduction, replacement and case conversion produced another six objects.
These counts describe targeted experiments across different SDK snapshots.
The project-wide installed build remains the source of the aggregate count.
No Strict or self-hosted completion is inferred from these runs.


## Runtime math and range reduction

The SDK6k archive contains fifteen members. The installed check compares
the ordered member names and strong math definitions, then runs two
images and compiles six original consumers. A binary stream of 34,050
float and double results covers exponentials, logarithms, hyperbolic
functions, hypotenuse, powers, adjacent values, exponent extraction and
the error functions. The oracle uses Decimal for elementary finite
arguments, independent representation checks and Python math functions
for selected operations and exceptional cases. On Linux the largest
observed binary64 distances for pow, erf and erfc were 18, 6 and 25 ULP.
Adjacent values and exponent extraction matched exactly.

The next member, `trigs.obj`, has separate Native entry points for sine
and cosine on float, double and x87 long double. A fixed window of a
16,640-bit reciprocal reduces the argument to a quadrant and a small
signed remainder. The small-argument kernel already used for extended
precision supplies both results. The original bounded C provider keeps
its own names, range checks and error behavior. A headers-only request
still rejects the full-runtime operation.

The SDK6m source projection ran three images returning 42 and compiled
six consumers. The expanded stream had 38,590 results. The largest
observed sine and cosine distances were zero ULP for binary32 and one
for binary64. A separate 334-pair x87 run included signed zero, tiny
values, neighbors of pi/2, consecutive large integer positions, and the
largest finite value. Its oracle checks every reciprocal limb using
integer arctangent series, then divides the exact binary input by
high-precision pi and evaluates both functions in Decimal. The greatest
observed distance was two ULP for each function. These finite samples
support regression testing under nearest-even rounding. They provide
no correct-rounding guarantee.

The bounded regression uses an x86-64 disassembler. Use `--objdump`
to supply a compatible tool when the default one lacks that target.

```sh
python3 dev/tests/native_s40_bounded_math_cli.py --root "$SDK" --directory "$OUT/bounded"
python3 dev/tests/native_s40_numbers_cli.py --compiler "$SDK/bin/cxc" --directory "$OUT/constants" --installed
```
