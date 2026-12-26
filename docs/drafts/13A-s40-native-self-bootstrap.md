# S40 actual Native Strict CXC self-bootstrap

The selected product is the complete Native CPU CXC driver defined by
dev/Makefile, not an auxiliary interpreter, Cpp2 fixture, individual
kernel or host-compiled maintenance binary. The authoritative configured
CXC_NATIVE_SOURCE_IDS expansion supplies every engine source; the real
cxc.cpp and cppgm.cpp (-Dmain=cxc_native_main) entries supply the same
driver closure. No hosted GCC pass/link input, external compiler,
replacement implementation, seed object or existing binary is admitted.

The new sdk/native_self_bootstrap.py is an actual fail-closed generation
runner. It expands the formal Make source set, checks each physical
source identity, allocates a fresh output tree, invokes the exact selected
Native Strict CXC for each required source in order, requires actual
accepted per-object safety/diagnostic/dependency facts and physical ELF
objects, and only links when every required source is accepted. The
second generation is attempted with the actual newly linked compiler,
not a maintenance seed; the previous real S39 compiler regression then
runs using the actual second generation. The selected installed SDK
headers/runtime are explicit genuine inputs, not claimed as independently
rebuilt by this script. A successful version query or isolated native
compile does not prove self-bootstrap.

The actual Native Make inventory has 707 unique engine IDs plus the two
entry sources (709 required TUs). Existing historical sdk/bootstrap.py
requires engine==gcc and hosted GNU components; PA35's historical ladder
uses host configuration/toolchain components. Neither qualifies here.

Initial actual source admission must be tested, not inferred. The
cxc.cpp entry includes cxc_platform.h, which requires cerrno, cstdio,
cstdlib, cstring, iostream, string, vector and POSIX definitions. The
installed current minimal Native SDK supplies eight headers only. The
actual compiler implementation additionally uses dynamic standard
library containers, ownership/heap and exceptions, complex typed C++
and cross-TU calls. The real driver/host_environment.cpp obtains a
generated cppgm_builtin_host_config.h from the historical compiler probe;
the current native SDK does not provide a safe genuine replacement.
No placeholder header or host environment is silently admitted.
These are pre-run constraints, not claimed actual compile diagnostics.

The attempt records raw argv/stdout/stderr, observed per-action elapsed
time and physical proof, actual accepted and not-attempted counts,
link and product tests only when genuinely executed. An actual blocked
source retains failure evidence and leaves later actions and generations
not attempted. A blocked receipt is not a completed S40.

Actual first-candidate observations pending the shared authorized run.
