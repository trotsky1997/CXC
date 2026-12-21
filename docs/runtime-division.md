# Verifying CXC runtime division

The [freestanding integer runtime](../sdk/runtime/integer.cpp) implements
six C linkage helpers for 128-bit division, remainder and combined division.
The [Lean model](../formal/Division/Division.lean) checks their arithmetic
and trap contracts. The SDK needs no Lean installation. The GNU 128-bit type
and bit-scan builtin are internal compiler runtime facilities.

## Algorithm and proof

The code tests for zero before all division and bit scans. A quotient below
four takes at most two subtractions. If the dividend fits in a 64-bit word,
the nonzero divisor also fits. Division then uses the machine word type.
A power of two admits a shift and a mask on unsigned magnitudes. The
[GNU bit operation contract](https://gcc.gnu.org/onlinedocs/gcc/Bit-Operation-Builtins.html)
requires nonzero input for the single-argument leading-zero builtin.

A divisor below 2^32 allows a 64-bit leading division followed by two
base-2^32 steps. Each new numerator is the previous remainder times 2^32
plus the next digit. The remainder is strictly below the divisor. This
keeps the numerator below 2^64 and the quotient digit below 2^32.

For larger divisors the leading-zero difference aligns the top set bits.
The first quotient bit may be zero. With n bits left, original dividend A,
divisor B, current quotient q and residual r, the invariant is

```text
r + B * 2^n * q = A
0 <= r < B * 2^n
```

Each iteration doubles q, conditionally appends one and subtracts the
trial divisor, then halves the trial divisor. At n = 0 the invariant
identifies the unique Euclidean quotient and remainder.

| Lean source | Checked result |
| --- | --- |
| [Kernel](../formal/Division/Division/Kernel.lean) | `align` proves the shift is below 128 and the aligned divisor fits. `sweep_exact` proves arithmetic and a bounded-state trace for every iteration. |
| [Digits](../formal/Division/Division/Digits.lean) | `digits_exact` proves all three division steps, including numerator, digit and quotient bounds. |
| [Unsigned](../formal/Division/Division/Unsigned.lean) | `unsigned_exact` checks the dispatch guards and equality with natural-number division or the zero-divisor trap. |
| [Signed](../formal/Division/Division/Signed.lean) | `signed_exact` proves the signed wrapper against `Int.tdiv` and `Int.tmod`, including the sign of the remainder, minimum magnitude and the two trap conditions. |
| [Cost](../formal/Division/Division/Cost.lean) | `saves_iterations` and `cost_cap` bound source-level loop body executions. |

The [counterexamples](../formal/Division/Division.lean) check two tempting
rewrites. Relaxing the small-divisor limit by one bit breaks division of
2^64 by 2^32 + 1. The last numerator would wrap to zero. The correct
quotient is 2^32 − 1 with remainder 1. The repaired dispatch uses binary
division. Also, masking a negative dividend directly can give remainder
1 where truncation toward zero requires −3.

The old alignment loop shifted left k times and tried k + 1 bits on the
way down, where k is the base-two logarithm of the nonzero quotient rounded
down. This costs at most 255 loop bodies. The new implementation needs at
most 96, with strict savings whenever the quotient is nonzero. Both limits
have checked witnesses. The count excludes branching, fixed-cost paths,
word divisions and machine-level scheduling.

The model assumes exact extraction of the input words, the documented
bit-scan semantics, 32-bit unsigned digits, 64-bit unsigned words and a
two's-complement 128-bit extended integer. It treats a valid non-null
remainder destination as writable, and a null destination as discarding
the remainder. The compiler and ABI lowering are tested separately. No
proof of the generated machine code or timing follows from the model.

The runtime deliberately traps for a zero divisor and the minimum signed
value divided or reduced modulo −1. Tests call the helper functions
directly for these cases. The [C++ arithmetic rules](https://eel.is/c++draft/expr.mul)
allow undefined behavior in those source expressions, so ordinary user
code cannot depend on reaching a helper trap.

## Reproduction

Use the Lean version from [formal/lean-toolchain](../formal/lean-toolchain),
Python 3, GNU nm and size, and a hosted CXC SDK. The runtime test uses
the same freestanding flags as [the SDK](../sdk/common.sh). For the
optional timing comparison, extract the original source from the repository.
Use a private scratch directory for the baseline and reports.

```sh
d=$(mktemp -d)
git show 2a11c726a:sdk/runtime/integer.cpp > "$d/before.cpp"
python3 -I sdk/tests/proof/division.py --model-only
taskset -c 7 python3 -I sdk/tests/proof/division.py --cxx "$CXC" \
    --baseline "$d/before.cpp" --blocks 7 --rounds 96 --json "$d/linux.json"
python3 -I sdk/tests/proof/division.py --cxx "$MINGW_CXX" \
    --baseline "$d/before.cpp" --blocks 5 --rounds 64 --json "$d/windows.json"
```

Set `CXC` to the Linux hosted driver and `MINGW_CXX` to the CXC SDK's
x86_64-w64-mingw32-g++ cross driver. The Windows command requires working
Windows executable interoperability, as in WSL. Adjust CPU affinity to an
available logical processor. Omit `--baseline` for correctness checks alone.
Override `--nm` and `--size` when the host binutils cannot read the target.
The [runner](../sdk/tests/proof/division.py) records all measurements, source
and binary hashes, results by group and a checksum for each fixed workload.

The audit checks the dependencies of 22 theorems against a list permitting only
`propext` and `Quot.sound`. Lean and independent Python integers agreed on
10,598 inputs, including 131 exceptional inputs. The remaining 10,467
inputs ran through [a C++ ABI probe](../sdk/tests/proof/division.cpp) with
both hosted helpers and the actual CXC symbols at -O0 and -O2. A renamed
copy also exercises all six direct calls, including null remainder outputs.
Each configuration runs [the SDK arithmetic regression](../sdk/tests/special/rt_arithmetic.cpp)
and 15 separate processes for zero divisors and signed overflow. On the
tested x86-64 targets each process must observe an illegal instruction.
Unexpected failures and unexpected successful returns fail the check.

For the combined helper, the inspected Linux SysV caller passed two register
pairs and a remainder pointer and used RDX:RAX for the quotient. This
MinGW GCC 17 caller used a hidden result pointer in RCX, addresses of the
input values in RDX and R8, and a remainder pointer in R9. The C++
declarations stay unchanged for both targets. Each object must define
all six symbols with no unresolved helper references.

## Measured trade-offs

These are observations on an AMD Ryzen 7 7840H with the CXC GCC 17
20261213 toolchain, Linux under WSL and Windows PE executables on the host.
The [benchmark](../sdk/tests/proof/division_bench.cpp) uses 8,192 fixed
pairs per group, a shared caller object, warmup, four baseline runs for
calibration and paired A/B/B/A blocks. Numbers below are median wall
nanoseconds per unsigned combined call. Percentages are median paired
changes within blocks and can differ from the ratio of the two medians.

| Input group | Linux old → new | Linux paired | Windows old → new | Windows paired |
| --- | ---: | ---: | ---: | ---: |
| Powers of two | 317.720 → 7.396 | −97.6% | 316.484 → 11.925 | −96.1% |
| One-word operands | 172.013 → 5.524 | −96.4% | 172.159 → 10.721 | −93.8% |
| Wide dividend, small divisor | 607.045 → 11.471 | −98.1% | 576.489 → 15.563 | −97.2% |
| Mixed divisor widths | 320.688 → 150.623 | −52.8% | 310.173 → 144.963 | −50.9% |
| Full-width pairs | 5.255 → 4.873 | −1.3% | 9.306 → 9.882 | +8.3% |
| Close magnitudes | 9.662 → 8.445 | −10.9% | 15.084 → 13.531 | −11.2% |
| Dividend smaller | 2.973 → 2.929 | −1.3% | 5.481 → 5.502 | −0.7% |
| Equal inputs | 4.614 → 3.713 | −30.2% | 9.858 → 10.307 | +7.8% |

System load varied. A/A variation for mixed widths was +6.5% on Linux
and +7.3% on Windows. For the four short groups it reached +54.3% and
+21.2% respectively. Full-width Windows pairs showed an 8.3% slowdown
with +2.5% A/A variation. Repeat short-call measurements on the intended
deployment machine. The total size of .text sections changed from 1,423
to 1,286 bytes on Linux and 1,424 to 1,808 on Windows at -O2. Debug
objects at -O0 grew from 1,158 to 2,102 and 1,616 to 2,560 bytes
respectively.
