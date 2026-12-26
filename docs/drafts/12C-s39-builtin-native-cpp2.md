# S39 built-in Native Cpp2 scalar subset

This is a bounded in-process frontend for the scalar syntax of Cpp2
(function names before the parameter list, typed parameters and local
initialization, expression or block bodies). It is not a claim of full
Cpp2 or C++ conformance. Unlike earlier external-translator prerequisites,
no cppfront executable, generated file, language-server wrapper or hosted
compiler is required. A real .cpp2 source is read once through a regular
file descriptor; original bytes and identity are the actual TU dependency
input. The projection is in memory and CXC's real C++ frontend, typed
semantics, Strict scope/CFG proof (when explicitly selected), LowIR,
machine and ABI checks produce the object. Ordinary mode makes no Strict
claim. Cross-object C++ ABI is the current normal C++ scalar ABI.

The accepted grammar is earlier defined scalar functions with int,
unsigned int and bool, const by-value input parameters (optional in
prefix), explicit typed initialized locals, assignments, returns,
parenthesized if block/else, nested blocks, decimal scalar literals
and supported builtin unary/binary expressions and direct calls.
No templates, ownership modes, deferred initialization, modules,
preprocessing directives/forced macro input, pointer/class ABI,
mixed raw C++, implicit hosted fallback, interpreter or syntax-only
request, or complete upstream grammar is claimed. The actual limits
are 256 KiB input, 32768 tokens, 256 functions and nesting budget 64.
Unsupported tokens and grammar are refused at the original source,
before the actual object transaction.

Literal .cpp2 one-source Linux x86-64 CPU C++23/26 -c -o OBJECT
selects the built-in route. --cpp2-facts=PATH adds an observation to
the existing transactional object/fact output set: original source and
actual object byte counts, copied and synthetic token work, actual
mapped/unmapped byte extents and map query work. Real original raw
dependency facts can be used by current ordinary incremental builds.
The derived syntax is not itself proof; the existing native checks
must accept it. Rejected compilation cannot publish an accepted object
or frontend/dependency proof or replace an earlier valid output.
Definitive and unsupported Strict findings remain distinct.

Primary syntax reference: https://hsutter.github.io/cppfront/cpp2/functions/
and mixed-language context:
https://hsutter.github.io/cppfront/cppfront/mixed/ .
No manual hash verification or external translation is part of this gate.

Actual observations after shared candidate build.

## Actual candidate observations

The actual restored compatible GCC14.2 CXC build ran 41 affected C++
compilations plus one link, 30.406184250 s. The real direct parser and
source-map units linked the actual configured objects: parser unit
build 1.008748837 s, run 7.365478 ms; map unit build 0.869310118 s,
run 1.836129 ms. Both returned zero. First public compile was refused
by the outer existing cppgm driver option allowlist before the native
toolchain recognized --cpp2-facts. The observed rejection is retained.
The sole precise correction registers that option in cppgm.cpp; the
actual affected cxc_native entry compilation and link took 8.255749471 s.
Fresh real SDK install took 68.983900 ms; the subsequent direct gate
passed all nine actual observations in 69.273011 ms.

The accepted original Cpp2 source was 126 bytes; 132 generated in-memory
bytes, 47 actual lexed tokens, 2 functions, 1 parameter, 5 statements,
39 exact copied tokens, 1 synthetic token, 85 copied bytes, 5 anchored
bytes, 42 explicitly unmapped separator bytes, 80 map segments. The
actual map recorded 34 point queries, 19 point reuses, 111 lookup steps
and zero range queries for this compile without typed facts. The actual
dependency receipt records exactly one original source identity and
126 original bytes, no include probes, complete and cacheable; the actual
Make dependency refers to the same original .cpp2 source. Compile
6.799996 ms emitted 2496-byte object with accepted Strict checks,
2 runtime functions, one actual runtime call check, 13 CFG nodes,
16 node-work steps and 16 machine instructions, validated ABI/LowIR/
machine/object. Real internal link 4.067449 ms emitted validated
4096-byte executable; run 0.248120 ms returned 42.

The genuine directive, compound-token, unsupported parameter mode,
partial initialization, 257th function and explicit macro preprocessing
refusals each returned 1 and retained preceding accepted object
and frontend/dependency reports. No external translation or additional
compiler was invoked by the production compile. This is only the
documented scalar subset, not full Cpp2 or arbitrary mixed-source proof.
