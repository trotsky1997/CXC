# S40 G1: original posttoken counted writer boundary

CP112 actual matching CP103 posttoken entry 2259B failed preprocessing
at 4:2 (iostream), rc1 in .620966573s. No object/link/target.
Clean concrete migration (not a Native iostream substitute): actual
PostTokenWriter has a selected sink by build role. Its Native role is
the existing cx::native::OutputStream through support::byte_output;
the explicitly Hosted maintenance role uses the existing genuine
std::ostream. The existing preproc and toolchain Hosted callers are
not altered. Preserve the existing owned buffer and 64KiB threshold,
token forms/type names/uppercase hex/counts/raw spans/header lines and
destructor flush. A failed write/flush is sticky; return false and do
not serialize or retry any subsequent records. No claim about new
allocation-failure behavior. Actual posttoken entry reuses the already
verified stdio batch/status/diagnostic helper from pptoken, preserves
prior stdout before stderr, internal status 70, and first failing
output returns status1. No old API shim or generic SDK change.

One actual ordinary writer original compile-only first, same immutable
CP103 as standalone lexical graph; stop at actual first diagnostic.
The original writer genuinely references TokenKindName and
FundamentalTypeName; if accepted, inspect actual ELF/typed imports
before compiling only necessary same-context providers. No older
SDK mix, fake tokenizer or actual prior provider replay.

Prepared real writer API fixture (not a parser or source of tokens):
concrete PostToken API records for simple, identifier, normal integer,
floating, character and string data, multichar invalid, imaginary,
signed/unsigned BitInt, four UD forms, invalid/raw counted NUL/high,
header line and EOF. Uses genuine owned 64KiB threshold and destructor
final tail, and /dev/full real ENOSPC sticky failure. Direct fixture
execution is pending actual provider closure and separate authorization;
verify exact binary output including embedded NUL, physical writes and
no later retry, 65536B threshold + 5B tail, same selected runtime.
No full posttoken, configured source-set, Strict or self-bootstrap claim.

CP113 actual writer compile-only PASS: rc0, 2.267773290 s,
31336B ordinary Linux x64 ELF, 11 strong writer definitions including
the actual C1/C2 cx::native::OutputStream& constructors, D1/D2,
write, write_line, flush and append. Physical two named project
imports TokenKindName and FundamentalTypeName; actual selected
output_write/output_flush, no ostream import. 43 input identities,
106921B, 296 include probes, 369 typed direct calls, 61 functions,
1431 LowIR instructions. Raw posttoken-writer-counted-original-cp113.
No provider mix/link/target/direct fixture or whole-tool claim.
