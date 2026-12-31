# S40 elementary Native functional prerequisite (not a complete header)

The actual original selected CX entry crossed the newly installed
algorithm and stops at nlohmann/json.hpp:23:2 for missing functional.
Actual vendor lexical uses comprise typed and transparent less (e.g.
19744, 20343), equal_to (19756), hash of string/bool/integer/unsigned/
floating/JSON (6316 onward), and an owning std::function parser
callback (12910). The existing cxlib functional uses include_next,
even in freestanding mode; the existing owning cx/function.hpp
requires absent bits/invoke.h, bits/refwrap.h, new and more complete
traits. Simply publishing a forwarding façade would not satisfy this
actual closure.

This new dependency-free-in-the-host-sense owned functional_core.hpp
uses the prior genuine owned utility/type-trait kernel. It implements
the actual typed and transparent less/equal_to comparisons (ordinary
valid relational operations, not unrelated-pointer total-order
guarantees), direct callable invocation preserving actual forwarding
and result category, and a non-owning lvalue-only reference_wrapper
with true address acquisition, get/conversion/forwarded call, ref,
and cref. Temporary ref/cref are deleted; borrows require the caller
to preserve the referenced object's lifetime. No allocation, no
member-pointer INVOKE or complete std::reference_wrapper contract,
no owning callback, no hash specialization, and no std bridge or SDK
profile change. These are concrete prerequisites to future actual
owning function support, not a claim that full vendor <functional>
is supplied.

The actual focused ordinary Native fixture has four compile-time
category/type assertions and sixteen runtime checks: typed and
heterogeneous transparent custom comparisons; direct free function
and function pointer; forwarded reference result; actual borrowed
mutable/const references and rebinding; overloaded address-of bypass
via actual builtin; three callable-object invocations and observed
state; lvalue/rvalue forwarding through selected function pointers.
Separate invalid temporary ref and cref compile controls must reject
without objects; the same positive original source in Strict must
refuse general generic/reference/callable proof. The fixture explicitly
uses current selected SDK and only the actual task-owned source
header prerequisite, not an installed new functional header.
Raw true Native compiler/typed/dependency/object/link/target and
negative diagnostic evidence is retained; no host fallback. Prior
installed header gate is untouched, and full S40 remains blocked.

## Actual focused result

The first exact gate passed all six actual actions (1.654542398 s
outer / 1.574221046 s inner), using the existing explicitly selected
freestanding-header SDK and actual owned prerequisite source.
Ordinary Native compile (0.353711772 s) produced 16,920 object
bytes and actual typed evidence: 23 instantiated entities, 672 walk
nodes, 1,129 type requests/131 type rows, 242 entity requests/126
entity rows, 85 declarations, 296 expressions, 241 conversions,
34 direct calls and three dependencies. Physical source/header facts
observed 10,562 bytes, four identities and three include probes.
The actual Native internal linker (0.179605512 s) validated two
objects, one core archive (two members decoded/zero selected), 45
sections, 61 symbols and 90 relocations, yielding an 8,192-byte
image. Its executable returned 42 (0.016692660 s), validating four
compile-time assertions, sixteen runtime cases, three actual
callable-object invocations and the actual owned/reference state
effects.

The identical positive source in Strict exited 1 (0.527693469 s)
with 64 complete CXN0001 diagnostics, zero omitted and no object.
Both actual independent temporary borrow controls exited 1
(ref 0.175622905 s, cref 0.191194091 s), each with one complete
real semantic "use of a deleted function" diagnostic and no
object, at the respective source line 4:20, written token range
4:20–21 inclusive. Each of six actions observed exactly one
actual execve; no alternate compiler/linker or connect. No action
was repeated. These are true ordinary functional prerequisites,
not the missing selected vendor header or full Strict bootstrap.
