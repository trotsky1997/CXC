# S40 G1 · Native driver publication and phase timing

The selected Linux x64 freestanding runtime now exposes
`cx::native::retain_output_backup` under `native-linux-platform-paths-v2`.
The older v1 component cannot retain the destination inode. The installer,
discovery, archive reader and CX runtime contract agree on v2.
The existing platform header remains the ABI boundary while the selected
runtime is built from headers and ELF archive members. The driver-private
transaction and phase clock add no public standard library interface.

## Publication

The caller controls the parent directory and supplies paths without
concurrent modification. Each temporary payload is in a fresh sibling
directory. An existing destination must be a regular file. The compiler
uses a second sibling to hold a hard link to the original inode. The
runtime checks path extents including the final NUL, the sibling prefix,
the staging leaf and the source type without following the final symlink.
An existing staging leaf is never replaced by the backup operation.

The driver checks both original identities again before renaming the new
payload. Destruction before commit restores an existing output or removes a
newly created output if its identity still matches. A failed restoration
leaves the previous inode at the backup payload for manual recovery.
Consumers commit only after all requested outputs are published. Visibility
changes one rename at a time. There is no crash recovery, multi-file atomic
visibility or hostile-parent guarantee.

## Clocks

The toolchain now uses the existing checked phase clock. Module units and
the complete batch record exact unsigned nanoseconds. Front-end and lowering
measurements convert the difference to milliseconds. Equal readings are
valid. A reversed reading or failed query cannot yield an invented interval.
On the hosted compiler the source is steady_clock. The selected Native
runtime uses its monotonic clock operation.

## Reproduce

Run from CXC on Linux x86-64 with a matching installed SDK.

```sh
set -eu
out=$(mktemp -d)
python3 -B dev/tests/native_s40_link_transaction_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$out/publish"
python3 -B dev/tests/native_module_batch_registry_cli.py \
  --compiler "$SDK/bin/cxc" --sysroot "$SDK/sysroot" --directory "$out/batch"
```

Both installed Native transaction programs returned 42. They covered
rollback after an absent second payload, a pair of committed outputs,
a counted binary string, nonregular targets, appeared and replaced names,
hard-link identity, failed recovery and malformed backup requests.
Changing the backup export in an isolated SDK copy produced inspect
status 2. The real driver handled eleven module-batch actions including
two internally linked executables returning 42 and five expected refusals.
The negative same-destination run preserved every earlier output. Both
batches reported nonnegative unit timings within their total.

The standalone installed phase-clock program also returned 42. Its
runtime decoded two platform members and selected one. The ordinary
Native build of the full toolchain translation unit now stops at
`driver/toolchain.cpp:46` on the missing selected `<fstream>` header.
The module-batch test exercises the maintenance driver. The complete driver
has no Native Strict self-bootstrap acceptance at this point.

## Linux system-call checks

The installed candidate also passed the independent Linux x86-64 strace
runs. The phase test read CLOCK_MONOTONIC four times, never set the clock,
and reported exactly the measured 1,981,792 ns interval. The platform
fixture returned 42. Both missing-header controls failed without changing
prior products.

```sh
python3 -B dev/tests/native_s40_phase_clock_cli.py --installed \
  --compiler "$SDK/bin/cxc" --directory "$out/clock"
python3 -B dev/tests/native_s40_selected_platform_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$out/platform"
```
