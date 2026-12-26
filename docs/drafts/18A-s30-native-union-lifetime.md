# S30 Native Core scalar union lifetime

The C++23 [class.union](https://timsong-cpp.github.io/cppwp/std23/class.union)
and [dcl.init.aggr](https://timsong-cpp.github.io/cppwp/std23/dcl.init.aggr)
rules distinguish the active member from physical storage, and sequence a
built-in assignment's lifetime transition after its operand value
computations. This is a deliberately bounded Native Strict implementation,
not a general union, Result, allocator, PMR, or std::expected proof.

The semantic pass accepts only concrete public nonoverlapping-declaration
(no no-unique-address, bitfields or special member effects) scalar union
shapes with matching canonical scalar types, actual completed layout,
offset zero and full exact width/alignment. Local storage must use an
explicit designated scalar initializer whose actual analyzed DataMember
identity is retained. No default/positional, nontrivial, nested, copy,
reference escape, or loop-lifetime extension. Direct built-in scalar
assignments check the RHS against the previous active member, then switch
the tracked member; reads require the exact active DataMember. Unknown
branch states remain unknown: each arm starts from the entry snapshot,
and a bounded intersection retains only a member proved identical in both
arms. Returning paths are not pruned speculatively. Inactive read is a
definite CXN1004; unproved merging/lifetime is unsupported CXN0001. No
name-based special case for any Core header.

The actual lowerer still produces ordinary Native object-slot and
untyped union accesses. The separate existing per-field LowIR
initialization/closed address analysis receives one exact full-width
region per checked union object, after physical layout, type and slot
reconciliation (not duplicate overlapping initialized field facts).
The source active-state proof and independently validated physical
LowIR, ABI, machine and object proofs are all required. The capability
native-core-active-union-v1 reports actual layout/lifetime/read/write/
merge and physical region counts. Existing Strict rules remain enforced.
The Core public ScalarResultStorage and ResourceSlot use the same real
supported shape; ordinary wrapper/resource lifetimes receive their own
actual gates, not an imported or inferred Strict certificate.

The direct typed unit and actual public CLI source cover different
identity/branch cases, including RHS before transition and unchanged
prior positional refusal. A previously unsupported named union
declaration can now be validated, but the previous positional
initializer remains rejected at its actual declaration. A separate
mixed-width first-byte union remains fail-closed. Two real Native
executables must return 42; negative sources must not publish objects.
Actual shared build and measurements follow; no broad future container
or allocator proof claimed.
