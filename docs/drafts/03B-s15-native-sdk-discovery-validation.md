# 03B S15: actual minimal Native SDK discovery boundary

The explicit current Linux x86-64 query:

`cxc sdk inspect --root /absolute/SDK --target linux-x64 --json`

discovers the supplied minimal layout, without searching PATH, executing a
manifest-specified executable, invoking any external compiler, recursively
scanning the root, installing headers/libraries, verifying hashes, or
claiming a future SDK/runtime materialization. It runs within the actual
supplied native driver. Other host/target pairs have no current admission.
The current version, host, triple, profile and selected compiler/backend
are actual coherent facts. Headers and libraries are deferred (false/null);
their paths are not even probed.

## Exact descriptor and physical discovery

Read the one required `share/cxc/sdk.json` from the caller's explicit
root; there is no search fallback. The minimal profile is exactly:

```json
{
  "schema": "cxc.sdk.v1",
  "profile": "native-minimal",
  "version": "0.1.0",
  "host": "linux",
  "triple": "x86_64-pc-linux-gnu",
  "frontend": "bin/cxc",
  "sysroot": "sysroot",
  "files": {"bin/cxc": {"kind": "native-driver"}}
}
```

The version must equal the running CXC version; target and path meanings
are exact. The bounded reader accepts at most 16 KiB and the one fixed
JSON object shape. Duplicate names (including equivalent ASCII JSON
escapes), unknown or missing fields, wrong value kinds, mismatched
version/host/triple/profile or component coordinate/kind and trailing
data reject. The manifest is not a digest catalogue and no hash is
computed or compared. Its path-like strings are identity labels, never
arbitrary paths opened by the discovery process.

The root must be an explicit absolute normalized UTF-8 Linux path (no
dot/dot-dot, duplicate or trailing separators, embedded NUL/control
characters, system root, more than 4,096 bytes or 256 components). Spaces
and Unicode paths are real paths, not lossy or escaped guessed identities.
Walk only its actual ancestor components and exact fixed descendants
using anchored directory descriptors and non-following opens; refuse
linked or wrong-kind components. Open the manifest and driver as pinned
regular inode handles, read through those handles, not re-resolved names.
A FIFO, symlink or device cannot reach the read step. Verify actual CXC
`bin/cxc` is a regular executable with a 64-byte little-endian ELF64
x86-64 ET_EXEC/ET_DYN header and compare its device/inode identity to the
kernel's actual current `/proc/self/exe` image. A different copy of the
same executable is not the same-file witness. Require a real `sysroot`
directory; do not traverse it. No arbitrary external executable is
executed, and no full binary is read. The check is a bounded discovery
snapshot, not an immutable installation/trust guarantee for later
filesystem changes.

The actual work fields report bytes read from the manifest and driver
header and actual pathname probes (fixed rooted component and current
process/verified-handle acquisition). There is no synthetic capability
count, unrequested recursive enumeration, or performance claim.

## Test source and actual gates

The independent direct unit constructs an explicitly owned temporary
directory with the actual running unit binary's same inode as the
component, valid and invalid descriptor shapes, real symlinked
components and wrong kinds, invalid normalized root coordinates,
size bounds and recovery. The separate actual public CXC CLI test
copies the genuine new executable to the fixture and invokes that
actual copy, checks a Unicode root and true observed byte counters,
ignores explicitly deferred optional descendants even when linked,
rejects real symlinked root/manifest/driver/sysroot, mismatched
component kind, duplicate escaped JSON member, and a large manifest.
Failure has no accepted JSON output; all negative components stay
unexecuted. Existing later SDK installation and header/runtime consumer
work is not declared complete. Actual exact S15 shared recovery build/link completed in 30,109.955
ms, exit 0. No additional compiler build or product repair was needed.
The independent validator unit linked against the actual shared
`native_sdk_discovery.o` and passed 44/44, wall 1.439 s. Its positive
real same-file result measured 200 manifest bytes, 64 driver header bytes
and 19 pathname probes (the actual scratch root depth). It independently
confirmed real directory/file kinds, wrong inode, invalid JSON structure,
decoded-equivalent duplicate fields, path normalization, containment,
deferred descendants and bounded file reads.

The separate actual public CXC fixture passed 11/11, wall 0.174 s. Its
three accepted observations (Unicode/space root, undeclared symlinked
optional descendants, recovery after controlled negative fixtures) each
recorded exactly 200 manifest bytes, 64 driver header bytes and 20 actual
pathname probes. They returned the same real root, manifest, driver,
sysroot and same-file identity. The eight controlled negative runs
(root symlink, lexical dot-dot, manifest symlink, sysroot symlink,
driver symlink, decoded-equivalent duplicate JSON key, wrong component
kind and above-limit manifest) each returned 2 and no accepted stdout;
the exact diagnostics matched. The fixture runs with an empty PATH and
only invokes the real copied CXC executable. No negative file is
executed, no digest is verified or produced, and neither optional
directory was traversed. Actual positive individual discovery wall
observations were 3.236079, 1.936443 and 1.942062 ms, with unchanged work
counts; those are run timings, not performance estimates.

References:
[RFC 8259 JSON object member names and text limits](https://www.rfc-editor.org/rfc/rfc8259.html),
[C++ filesystem status and symlink semantics](https://eel.is/c++draft/filesystems),
[Linux openat and O_NOFOLLOW/O_PATH descriptor semantics](https://man7.org/linux/man-pages/man2/open.2.html),
[ELF gABI identification and executable header](https://gabi.xinuos.com/v42/elf/02-eheader.html).
