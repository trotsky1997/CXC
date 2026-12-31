# Ordinary Native runtime checks for CX

These checks exercise selected library interfaces reached by production
CX sources. They cover ordinary Linux x86-64 compilation, real ELF
linking and execution. Each target must return its expected status.
A passing runtime check alone does not establish a complete CX link,
a bootstrap generation or general standard library conformance.

## Running the checks

Use the integrated SDK built from the checkout. Use a fresh directory
per script. The installed checks compare the headers they consume with
the matching repository sources. On a cross-host machine the optional
runner must present the SDK and the test paths at their original absolute
locations.

~~~sh
set -eu
out=$(mktemp -d)
for test in pointer_ranges memory_resource in_place_bitset linked_list \
            byte_spans type_index string_predicates editor_containers \
            tuple_apply weak_owner consumer_keys multiple_keys expected_owner product_containers
do
    python3 -B "dev/tests/native_s40_${test}_cli.py" \
        --compiler "$SDK/bin/cxc" --directory "$out/$test" --installed
done
python3 -B dev/tests/native_s40_chrono_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$out/chrono" --host-cxx c++
python3 -B dev/tests/native_s40_noexcept_deduction_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$out/noexcept" --cx-root ../CX
python3 -B dev/tests/native_s40_product_containers_cli.py --compiler "$SDK/bin/cxc" \
    --directory "$out/ordered" --cx-root ../CX --installed
~~~

The following checks require an x86-64 Linux environment with Python,
strace, readelf and objdump. The guest checks used a read-only SDK
mount and disabled networking.

~~~sh
for test in shared_count shared_owner selected_tuple selected_char_string selected_string
do
    python3 -B "dev/tests/native_s40_${test}_cli.py" --compiler "$SDK/bin/cxc" \
        --directory "$out/$test" --strace /usr/bin/strace
done
~~~

## Observed behavior and limits

- The PMR checks track actual resources across translation units, check
  default-resource changes and test allocation refusal and recovery.
  The CX buffer trace independently checks that the allocation and
  deallocation totals balance for unequal resources.
- A selected optional can construct an immobile callback in place.
  Constructors and assignments remain constrained by the alternative's
  real operations. The original throwing-move rejection remains active.
  Direct tuple application forwards arguments and preserves reference
  and void results. The selected tuple arity and callable limits remain.
- The deque test crosses physical blocks and the circular table boundary.
  It checks stable surviving elements, returned iterators and destruction
  after erasing move-only records. Map updates preserve the existing
  node and the key on a hit.
- The string checks cover C++20, C++23 and C++29. Code-unit views borrow
  their owner. Positions use original element counts. Wide and Unicode
  owners do no implicit transcoding. A checked access shares the existing
  out_of_range provider with substr. Numeric parsing publishes an end
  position only on success. The selected no-exceptions profile stops on
  impossible allocation sizes. A separate traced check verifies that
  execution cannot continue after that failure.
- A const span may borrow a temporary vector or array within the full
  expression. Borrowing never extends the owner's lifetime. Writable
  views cannot bind to temporary storage. Byte views preserve the
  original extent and alias the source object representation.
- The type-index fixture links in both object orders. It checks public
  identities across translation units, distinct private names and the
  dynamic type of a polymorphic object. The implementation uses the
  selected Linux Itanium ABI and the runtime's private-name marker.
- A shared control block carries one implicit weak reference through
  object destruction. The threaded check holds destruction open while
  another thread tests expiry, tries to lock and releases the remaining
  observers. Separate cases exercise a weak member of the target, a
  secondary base, an erased view, an aliased member, typed null and
  external scalar new ownership. The original stack-address raw example
  is a compile-only check. Executing it would violate delete's storage
  precondition.
- In the traced strong-owner case each of three make_shared attempts
  allocated a single 119-byte block. The string reserved 104 bytes and
  the exception used a separate 112-byte block. Every range was unmapped
  with its original length. The tuple case released all ten mappings.
  Repeating the tests with the earlier owner and tuple headers confirmed
  that the current exception provider already releases that allocation.
- The date test walks all 146,097 days of a Gregorian cycle with an
  independent month-length calculation. It also covers negative epoch
  offsets, leap-century exceptions, year zero, the model's years 1 and
  9999 and both ends of the selected chrono year range.

## Consumers reached by the larger CX action inventory

- The build-artifact model has 16 fields. The selected tuple supports
  16 elements, including apply and tie. The previous ten-element input
  became a positive case. A 17-element tuple and bad indices still fail.
- Multiple-key trees preserve insertion order for equivalent keys.
  Repeated keys survive rotations and copying. Checks include failed
  construction, lower and upper bounds, erasure and mixed-key ordering.
- The combined expected owner can store wide records and copyable values
  whose move construction may throw. A nonthrowing error move lets the
  implementation restore the original error when the new value fails.
  The tests count live objects on failed copy and move, preserve refusal
  for throwing move-only alternatives and exercise direct transform_error
  on mutable, const, lvalue and rvalue alternatives.
- In function-template deduction a fixed noexcept condition is a boolean
  value. It has no template-parameter entity. The selected frontend now
  continues to the return type in this case. The test retains conditional
  noexcept(B) deduction and rejects an incompatible potentially throwing
  member. A privately installed compiler built and ran the real CX
  ByteCursor consumer. It decoded an octet, rejected a short read without
  advancing and read the remaining big-endian word. Both targets returned 42.
- The cancellation queue uses deque swap and move iterators. Transferring
  513 unique owners across block boundaries leaves the original source
  slots empty and preserves references to elements already in the destination.
  The Native append path also discards a partially constructed suffix on
  failure. This rollback check is specific to the selected implementation.
- Ordered JSON stores pairs with const keys. Relocation copies such
  records if moving can throw and a real const copy exists. A failed
  key copy destroys the staged prefix and any already constructed tail.
  The test checks live counts and aliases across failed reserve and growth.
  An unrelated throwing-move element still fails at compile time. With
  --cx-root the test also verifies the exact vendored JSON header and CX
  adapters, insertion order, independent copies, nested conversion to
  sorted JSON and rejection of malformed input. The installed compiler
  f769ca49de1640c6 produced both executable checks with return value 42.
