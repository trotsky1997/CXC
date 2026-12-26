# S40 actual Linux wait-status decoder and signed literal AND range

The real Linux interpretation component originally converted a successful
waitpid status using WIFEXITED/WEXITSTATUS/WIFSIGNALED/WTERMSIG, otherwise 2
(the failure of waitpid itself is checked separately). Extract the exact
Linux result-word semantics to the dependency-free actual shared
`sdk/runtime/include/cx/linux_wait_status.hpp` and use it at that real
hosted-Linux driver call site, and in the selected Native process provider
when that provider is integrated. Non-Linux behavior unchanged. Low seven
bits zero means exit, extract bits 8–15; 127 is stopped/continued sentinel
and returns 2; other nonzero low-seven-bit values map to 128 + signal.
Core bit and higher bits have no effect on signal extraction. This is
pure local arithmetic on int status words; it neither launches processes
nor proves waitpid, fork, descriptor lifetime, ownership, or a full driver.
Linux <https://man7.org/linux/man-pages/man2/wait.2.html> documents these
status categories; Linux wait word encoding is the platform constraint.

Actual preceding installed compiler failed to compile this exact Strict
helper at original header line 10:12 CX3008, signed integer range safety
is unproved, 15.830143 ms and no object; no target execution. First
LowIR-only invocation included sysroot incorrectly and refused in
5.639377 ms; corrected dependency-free ordinary Native LowIR-only
invocation succeeded in 7.374679 ms. Actual i32 parameter spill/load,
AND 127, typed signal slot store/load, SHR 8, AND 255, then actual
`add nowrap i32 128,signal`. No fabricated source proof.

Current narrow integer solver transfer only for selected actual physical
signed i32 AND and a literal encoded with no high bits and low in
[0,INT32_MAX]: result has no sign bit and cannot numerically exceed that
nonnegative mask (all set bits are a subset). This actual result gets
[0,mask], or minimum of both actual nonnegative literal operands, and
ordinary typed dataflow carries the range via genuine store/load. Other
signed masks and bitwise operators preserve the existing conservative
full range; ordinary same-type signed addition still needs proof and
can reject high masks/additions, mutated or unrelated slots. No rule
for arbitrary pointer/bit ownership, dynamic mask transfer, signed
overflow, or general wait syscall. Actual typed source operations still
must match LowIR/ABI/MIR/machine/ELF proof.

Focused source fixture uses eleven exact result words incl negative
all-ones, target42 only after real internal link, five precise unknown
signed-range controls; direct LowIR unit ten cases (both exact operand
orientations, mask zero, maximal safe positive mask, larger mask,
dynamic/negative mask, OR, typed spill/load and overwrite). Independent
wider status-word workload and actual local process provider separate.
Actual current candidate verification pending; no self-bootstrap generation.

## Actual current first direct gate

One compatible maintenance build: six CXX actions plus link,
14.365859475 s; actual compiler 39,310,000 B. The first combined SDK
installation refused actual allocation provider missing <cstdlib>,
370.011079 ms; retained raw, not a success. Same unchanged compiler,
separate actual core profile installed in 207.362232 ms. Direct
wait-status source 8/8 first pass in 93.155324 ms, actual Strict
compile 9.982104 ms; 11 selected calls, four actual integer rule
operations all proved (102 work steps, 33 state cells), validated
LowIR/ABI/machine/object, 100 machine instructions, 368 code bytes,
3,464 B object. Internal link 3.510072 ms, two objects and 21 validated
relocations; actual 4,096 B executable returned 42 in 0.498105 ms.
Five distinct unsupported signed-range additions refused CX3008, no
object. Actual direct LowIR unit 10/10 first pass, unit link
1.530877926 s, run 3.624543 ms. This is a bounded arithmetic proof
and maintenance compiler, still not full self-bootstrap.
