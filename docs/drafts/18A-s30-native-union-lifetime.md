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

## Actual first-product S30 observations

The actual formal compatible S27 configured compiler cache was restored,
with 724 dependency files relocated to the current task root. The sole
normal CXC build compiled four actual C++ translation units and linked in
12.189178331 s, rc0. No product correction or further compiler build.

The fresh core Native SDK install produced 38314384 installed bytes, eight
actual headers (8952 bytes), two runtime objects (2984 bytes) and their
3374-byte archive; runtime compilation 15219706 ns. The actual current
Native union CLI passed 11/11 first time on that SDK. Both genuine internal
executables returned 42:

| Actual source | compile ns | link ns | execute ns | layouts | lifetimes | reads | writes | merges | physical regions |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| switch after reading old active member | 6114077 | 4202132 | 262210 | 1 | 1 | 2 | 1 | 0 | 1 |
| same alternative in both branches | 7028878 | 3276685 | 293537 | 1 | 1 | 1 | 2 | 1 | 1 |

The actual inactive member read at 2:40 and RHS-before-transition read
at 2:41 both reject CXN1004 (definite, unsupported=false). The ambiguous
branch read at 2:65 rejects CXN0001 (unsupported=true), not guessed active.
The mixed-width union fails at 1:1, and the previous original positional
initializer still fails at 2:13 after its now-checked union declaration.
None of these negative sources publishes object output.

The first direct typed unit run failed in its inherited parser harness
because the actual Native driver's grammar-mode bit for standard
designated initializers was absent. Only six new direct test cases were
adjusted to mirror the actual Native parser option, without supplying
host predefines/system headers or invoking a hosted frontend; actual
product was unchanged. Retain raw first unit failure. The same final
compiler objects linked the updated direct unit in 7.056296431 s; actual
174/174 cases pass in 146768247 ns. The separate inherited actual public
Native Strict CLI passes 171/171 in 3.700265253 s, including unchanged
positional-union refusal with its newly precise location. No presumed
speedup or additional product build.
