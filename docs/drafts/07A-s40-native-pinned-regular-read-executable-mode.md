# S40 pinned regular read executable-mode metadata

The actual original SDK discovery additionally checks at least one of
S_IXUSR/S_IXGRP/S_IXOTH on the verified regular reopened driver inode,
before the ELF prefix and current executable identity. CP161's direct
bounded pinned-read gate passed; do not replace this permission predicate
with public path metadata or infer executability from ELF contents.

Narrow shared provider metadata adds one bool derived from actual
Linux stat mode & 0111, both initial pin and refreshed same-inode reopen.
No new permissions operation, public raw descriptor, path fallback, or
change to extent/identity/read/EOF policy. The caller must reject driver
metadata executable=false after open; non-driver ordinary reads keep
their existing semantics. No promise of successful exec permission
under other kernel policy.

The existing real direct runner unchanged, changed provider+consumer
compile once using same selected CP159 compiler and explicit SDK,
internal link and target42 in one fresh controlled fixture directory.
Existing fixture now asserts ordinary non-executable metadata false at
pin and reopened handle, actual running image true before and after
reopen. The earlier genuine direct proof is retained as historical;
new physical object shape must be observed before SDK v2 exact table.
No installed SDK or production migration yet. Actual direct gate passed below.

## Actual CP162 causal gate (same selected CP159)
Provider rc0 .317774936 s ELF 9,824 B, consumer rc0 .164991568 s
ELF 13,432 B, one internal link rc0 .968432241 s image 16,384 B,
target42 .032641520 s, observer0. Both actual dependency observations
accepted/complete. Link proof accepted 3 objects, 13 archive inputs,
29 decoded members, zero selected members, 228 checked input relocs.
Physical provider 47 symbol entries including null, 23 nonlocal
definitions, no named imports; 15 physical sections, 6 decoded content
sections, 3 COMDAT groups and 55 exact RELA entries. Same original
controlled fixture assertions passed; ordinary nonexec pin & reopen
false and self executable pin & reopen true, no chmod or injected fault.
Actual target trace 43 openat/41 close/22 fstat/2 newfstatat/14 read,
one controlled rename/two truncate; no added permission mutation.
Raw `work/cp162-native-pinned-executable-mode-direct/receipts`, exact
new ELF and physical sidecars retained. This directly validates the
changed provider and consumer, not a selected installed SDK archive or
a production caller migration.
