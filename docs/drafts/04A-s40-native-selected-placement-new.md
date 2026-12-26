# S40: actual selected caller-storage placement new (draft)

The actual required CFG source has crossed the unordered_map barrier
and now reaches `support/memory/arena.h:6:2` written `<new>`.
The real Arena performs default array initialization in existing
caller-owned aligned storage and throws the existing actual bad_alloc
on real heap failure. Existing selected memory has true ordinary
allocation/deallocation and exception ABI, and private inline-slot
placement uses a distinct internal tag, not a public void* form.

The proposed selected combined memory-only new wrapper and owned
native_placement_new.hpp implement the exact nonallocating standard
scalar/array placement forms and matching placement delete forms,
returning the passed pointer with no allocation or destruction of
caller memory. Use the existing real exception declarations and do not
replace ordinary allocation or internal tagged placement. No promises
for general <new>, nothrow, overaligned allocation, handlers, arbitrary
pointer validity, or nontrivial-destructor array cookie. Actual caller
must provide writable, sufficient, aligned storage.

Direct actual first probe uses the real new wrapper source and
actual installed runtime. Exercise scalar successful construction and
throw (matching placement delete), dynamic positive caller-owned
trivial-destructor object arrays of runtime count3, constructor
partial failure and successful reuse in exactly the same caller
storage. Check actual returned pointer and unchanged sentinel bytes
outside the requested extent; no claim of physical array shape before
actual target success. Only the independently established process-
lifetime EH arena may map; no owner placement allocations. Unavailable
nothrow and identical-source Strict must reject before object.
This shape proof precedes the distinct actual Arena source/ownership
gate (real block growth and rewind, checked extents and alignment, exact
type-trait semantics), not full product, selected installation or
selfhost acceptance.

Actual direct measurements pending.

Actual direct first PASS5/5 outer3.532190233 s. Real ordinary
compile0.637384897 s, 7960-byte ELF /7 physical input identities
/7208 B /19 probes. Actual internal link1.117830897 s validates
8 objects/472 relocations/16388-byte image, 22 decoded/5 selected
archive members, 2 EH/2 RTTI members. Real target42 in
0.047181619 s, scalar successful construction/destruction and
intentional scalar throw, dynamic trivially-destructible array
count3 successfully constructed twice (6 successful elements),
intentional partial array constructor throw at attempt2 and exact
caller-storage recovery. Actual returned pointers match the provided
storage and all out-of-extent sentinel bytes remain unchanged.
One actual 1048576-byte previously established process-lifetime
EH arena map, no placement owner allocation and zero ambient output.
Unsupported `std::nothrow` actual semantic undeclared name at
unsupported.cpp3:18..20, rc1 0.356965319 s; same-source Strict
rc1 1.082978683 s,64 complete diagnostics zero omitted; no object.
This is actual scoped selected-source placement shape, not an
installed SDK, a general <new> claim, an arbitrary array-cookie
proof, or a full Native Strict generation.
