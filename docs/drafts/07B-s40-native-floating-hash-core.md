# S40 finite Native binary64 hash prerequisite

The actual vendor nlohmann/json.hpp uses std::hash<number_float_t>
at 6389 (default number_float_t double). The prior separately
accepted scalar hash prerequisite intentionally recognizes only
bool, exact int64_t, uint64_t and uint8_t. A complete string hash,
owning string representation, and full std::hash/std::function/
functional header remain separate actual prerequisites.

This separate owned floating_hash_core.hpp extends the actual
same scalar_hash primary with a double specialization, only when
the real Native radix/mantissa/exponent predefines and actual
sizes identify binary64. It uses actual compiler builtin bit_cast
to obtain the uint64 representation without violating aliasing,
normalizes both encoded zeros to the same deterministic size
result (because +0 and -0 compare equal), and otherwise preserves
the actual bit pattern. No floating arithmetic or comparison is
needed in the hash, including NaN encodings. This is deterministic
noncryptographic distribution, not a cryptographic/collision
resistance claim, general floating formats, or full standard
hash interface. The separately tested scalar-only header still
does not expose double; the new specialization exists only when
this new actual prerequisite is included. Float and long double
remain unsupported.

The actual focused ordinary Native fixture verifies five compile-
time type/value assertions and seven runtime groups, including
real direct double literals, independently specified raw binary64
subnormals, min normal, max finite, both infinities and three
quiet/signaling NaN encodings, explicit positive/negative zero
bit representations and repeat hashing of equal finite values.
It checks nine raw nonzero encodings and nineteen actual runtime
hash evaluations. Separate actual float and long-double negative
controls must reject without object; identical positive source
under Strict must refuse unsupported generic/64-bit floating
proof. Actual selected SDK cstddef/cstdint and owned source
dependencies, Native typed/dependency proof, true internal linker,
physical target return 42 and raw actual process evidence are
required. No source-level standard façade or new SDK component,
no prior scalar gate modification or repeated unrelated work.
S40 full dual Native Strict remains blocked.

The actual vendor callback lifecycle is also now concrete:
parse_event_t is an enum class with uint8_t underlying type,
the alias at 12910 is bool(int,event,BasicJsonType&), the parser
stores a const nullable callback (13367), tests bool occupancy,
and passes that const callback by value to the SAX parser
(12955, constructor 9136). The current finite move-only erased
local callback takes an int event and cannot be made that std
signature merely by renaming it. Copyable bounded actual target
ownership, enum-typed signature and const invocation, plus the
unbounded standard allocation/error contract, remain distinct.

## Actual focused result

The first exact six-action gate passed (1.890596372 s outer /
1.827700665 s inner). Ordinary Native compile (0.393474608 s)
produced 2,776 object bytes and true typed facts: 430 walk nodes,
637 type requests/45 type rows, 126 entity requests/83 entity
rows, 78 declarations, 161 expressions, 149 conversions,
17 direct calls, zero instantiated template entities (concrete
specializations) and eight actual header dependencies. Physical
input evidence recorded 15,586 bytes, nine identities and 15
include probes. The real internal linker (0.164682452 s) validated
two objects, one core archive with two decoded/zero selected
members, eight sections, 13 symbols and 36 relocations,
producing an 8,192-byte executable. The actual target returned
42 (0.012622412 s), validating five compile-time assertions,
seven runtime groups, nine raw nonzero encodings, nineteen actual
hash evaluations, equal zero-sign canonicalization and equality
repeat. No host or synthetic bit representation was substituted.

The unchanged exact positive fixture in Strict exited 1
(0.660541294 s), 64 complete CXN0001 diagnostics, zero omitted
and no object. Actual float (0.225206353 s) and long double
(0.231909725 s) unsupported controls each exited 1 with a
complete single semantic "variable of incomplete type" diagnostic
and no object, respectively source 4:32–35 and 4:38–41 written
ranges. Each actual action observed exactly one execve with no
alternate tool or connect; no repeated action. Full string hash,
std::function, the vendor header closure and dual Strict product
remain unavailable.
