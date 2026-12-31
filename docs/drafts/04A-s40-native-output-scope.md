# S40 actual explicit selected Native output prerequisite

Actual CXC first selected source crossed scoped cstdlib/cstring
then refused dev/cxc_platform.h:11:2 <iostream>. Existing genuine
cx/iostream.hpp implements virtual streambuf/ios/input/output
and standard stream globals, but requires the broad locale,
system_error, char traits/host bits, std::string/vector/shared_ptr,
charconv/limits, input/floating and actual init/lifetime closure.
Not appropriate to pretend it is supported by installing a
partial standard-named facade. Real production Redirect flushes
both C++ output streams and all C stdio before/after file descriptor
mutation; actual driver chains strings/characters/integers and
diagnostics with several std::ostream serializers still required.

This increment provides actual explicit cx::native::OutputStream
only. No std::ostream alias or counterfeit libc++ ABI. It borrows
an actual selected FILE (caller owns/closes it), or resolves
actual standard stdout/stderr on each operation. Output is
unbuffered because actual selected FILE implementation is
unbuffered. Exposes exact byte-length write preserving NUL,
bounded NUL-terminated text search (max1048575 bytes; otherwise
invalid without partial write), one character, signed and
unsigned full LP64 decimal (fixed 21-byte scratch and unsigned
magnitude for signed min), boolean 1/0, sticky status and actual
flush. No dynamic storage, virtual buffer, input stream,
locale/format flags, std::string or general formatting claim.
A future genuine string owner can supply actual data()/size()
through explicit write. Flush never clears failure; bad/null
borrowed FILE/input is rejected, later writes blocked. Caller
must keep borrowed stream alive; not arbitrary pointer Strict proof.

Actual focused direct scoped ordinary Native witness compiles
the real output provider and independent user source using actual
selected freestanding-stdio/errno SDK. Standard writer and
actual C stdio mixed before, inside and after real two-descriptor
capture, genuine shared descriptor duplicate/replace/restore
and close; exact physical redirected output (including NUL,
signed min and unsigned max decimal, bool) and error,
actual external stdout/stderr before/post original descriptors,
actual sticky read-only and invalid-input failures and untouched
file. Genuine internal link/target42 and raw process/syscall
evidence, no host fallback. If required source/target refuses,
report exact blocked status, no manufactured success. This
explicit Native prerequisite is not installed yet; actual
driver migration only after direct proof, not fake broad
standard stream inheritance. No S40 self-bootstrap claim.

Actual first direct scoped ordinary Native pass0, outer
2.027971471 s, inner1.852456800 s: 1 actual selected inspection,
2 genuine separate Native compiles, 1 internal link and target42.
Physical actual provider4328 bytes (compile0.517806 s), user object
8376 bytes (0.590134 s), retained provider object and actual
dependency/exec receipts for independent user consumption.
Validated internal link11 objects/3 archives13 decoded8 selected
(stdio10/7, errno1/1, base2/0), 430 relocations, image28832
bytes entry4216384, runtime request/hit/built1/0/1, EH/RTTI0,
TLS startup112 bytes/block128/8 relocations. Real link0.383474 s,
target0.097706 s. Actual original stdout pre-out/pre-c-out/post-out,
stderr pre-err/post-err, exact separate task-local redirected
output96 bytes and error14 bytes, untouched file0. Actual
descriptor duplicate F_DUPFD_CLOEXEC twice, dup2 four times,
write26 actual calls including explicit embedded NUL, signed
min and unsigned LP64 max, mixed C stdio and actual pre/post
flush. Target assertions verify sticky input/io failure and
borrowed ownership. No fake std::iostream or std::string use.

Physical read-only provider observation also found exactly two
COMDAT groups (constexpr standard constructor C1/C2 and inline
good). Selected archive packaging must not blanket-relax its
validation; adjust actual provider definitions as necessary and
retest selected object. Direct proof is prior genuine source
evidence, not installed output component or complete Native
Strict self-bootstrap.

Reproduce:
    python3 dev/tests/native_s40_output_scope_cli.py --compiler ACTUAL_INSTALLED_CXC --directory ACTUAL_RECEIPTS
