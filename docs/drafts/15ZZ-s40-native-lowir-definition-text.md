# S40 G1 · LowIR definition text

The production LowIR writer still emits each completed function before
lowering releases its body. Its private definition storage keeps the current
append in memory and spills the prefix after an append reaches 1 MiB. An
individual definition can be larger. The buffer, offsets and reorder table
are not a fixed bound on all memory used by the writer.

Hosted builds retain `std::tmpfile`. WASI Preview 1 retains its memory path.
The selected Linux x64 runtime uses its existing private directory and
exclusive descriptor operations under `/tmp`. It removes both pathnames
before attaching the update stream or writing text. A failed open, removal
or descriptor transfer rejects the spill. A failed first spill still counts
as a nonempty definition section, so the enclosing writer returns failure.
Sequential and reordered copies both check seeks and exact read counts.
The caller remains responsible for closing the destination.

## Reproduction

Run in a fresh directory on Linux x86-64 with procfs, a writable temporary
directory and a C++23 maintenance compiler.

```sh
python3 dev/tests/native_s40_lowir_definition_text_cli.py \
    --compiler /path/to/selected-sdk/bin/cxc --directory /tmp/lowir-check
```

An optional `--runner` supplies a same-path execution environment for Native
actions. For the failure control, pass `--readonly-runner` with a runner
that mounts the working tree read-write under the same absolute path and
leaves the rest of `/tmp` read-only. The test checks that both attempted
copies of the failed stream reject and leave empty output files. The host
control separately lowers the descriptor limit only in the fixture process
and restores it before the enclosing writer tries to save the failed stream.

## First storage check

The branch Linux x64 maintenance SDK with the v2 platform component compiled
`lowir/text_writer.cpp` without overlays or diagnostics. The 301,744-byte
object defines the production append, copy and write entry points. The
hosted GCC 15 control ran the full writer, including real literal formatting,
and released the function bodies before reordered output. Apple Clang gave
the same results. With the old writer the first failed-spill check detected
a false success.

The separately linked 74,080-byte Native test exercises the same production
definition storage using four actual hosted definition texts. It observes a
regular descriptor with zero links after both spills, checks closure after
destruction, rejects an unwritable destination and an invalid reorder index,
and compares both 2,097,405-byte results with the canonical writer. The
ordinary and read-only controls returned 42 under Rosetta. At this checkpoint the first
remaining writer dependency was `std::snprintf` in `lowir/literals.cpp`.

## Complete reader and writer

The Linux x86-64 literal writer now expands the original IEEE binary32,
binary64 and x87 fields with the same bounded decimal arithmetic used by
the selected string implementation. The hosted printf branch remains an
independent control. The shared core is included through the installed
selected header in a freestanding build. Each driver test checks its bytes
against the checkout and verifies its physical identity in the compiler
dependency facts.

The installed 6t SDK linked the full eight-object writer at 254,304 bytes
and the literal witness at 74,080 bytes. The 1,266 records matched the
hosted control, including subnormal values, signed zero, infinities, NaN
payloads, wide integers and round trips. The writer produced 2,097,500
bytes per stream. Ordered and streamed outputs matched byte-for-byte, as
did the canonical and reordered pair. Both read-only spill attempts
failed as required.

The 24-production-object reader, validator and writer linked at 598,408
bytes. Its 466-byte canonical IR, 66-byte argument diagnostic and 82-byte
assembly diagnostic agreed exactly with the GCC 15 hosted program. Both
tests use the ordinary x86-64 CPU backend with cxclinker. The executables
returned 42. This check exercises the LowIR chain independently of the
rest of the driver.

Run on Linux x86-64 with an x87 long double maintenance compiler. Append
`--readonly-runner` to the writer command for the spill failure control.

```sh
python3 dev/tests/native_s40_lowir_writer_cli.py \
    --compiler /path/to/sdk/bin/cxc --directory /tmp/lowir-writer
python3 dev/tests/native_s40_lowir_reader_cli.py \
    --compiler /path/to/sdk/bin/cxc --directory /tmp/lowir-reader
```

## Selected float and double strings

`cx/decimal_representation.hpp` contains the shared spelling logic. It
does not depend on `charconv` result types, so `<string>` can use it
independently of `<system_error>`. The Linux 6r differential check compared
11,298 values in three include orders for each edition. The C++23 output
matched the GCC 15 fixed-six `to_string` control at 690,629 bytes. C++26
and C++29 matched the shortest round-trip `to_chars` control at 221,291
bytes. Long double remains an explicit negative control.

```sh
python3 dev/tests/native_s40_string_floating_cli.py \
    --compiler /path/to/sdk/bin/cxc --directory /tmp/native-string-float
```
