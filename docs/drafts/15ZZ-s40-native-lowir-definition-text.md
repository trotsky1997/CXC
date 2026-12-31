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

## Observed scope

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
ordinary and read-only controls returned 42 under Rosetta. This is a Native
storage run and full writer compile. A complete Native writer link still
needs `lowir/literals.cpp`, whose first rejection on this SDK is
`std::snprintf` at line 466.
