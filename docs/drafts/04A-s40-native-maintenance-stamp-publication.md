# Actual maintenance stamp publication (S40 G1)

Dedicated WSLc GCC16.2.1 CP17 initial 709 actual CXX+link and
same-config ABI correction also 709 actual CXX+link, measured
222.010965209 and 232.252250256 seconds. Investigation found actual
local 709 dependency files: native_strict_scope.h referenced by
three, native_strict_report.h one. Local cmp unavailable, while
previous real Make recipes if ! cmp -s ... 2>/dev/null silently
treated missing compare as changed, replacing configuration,
toolchain, generated host stamp every invocation. All .compile_config
dependents then rebuilt; not a measured fine-grained increment.

The exact three maintenance stamps now use one tiny actual Python
byte comparator: identical bytes remove the temporary publication
only, retaining existing inode and mtime; differing or absent stamp
publishes atomically through the same directory via os.replace.
Only missing destination is handled as initial publication; actual
input/read/replace errors propagate instead of pretending changed.
No new package, host installation or user path; other non-stamp
recipes remain unchanged. This is maintenance configuration, not a
Native product proof or broad baseline.

Actual focused unit/recipe gate: new, identical, changed publication,
missing input and directory destination error; exact three existing
Make targets only (first generated, identical with same inode/mtime,
then deliberate compile flag change, unchanged other two). Real
compiler object actions zero, links zero. No broad maintenance build
repetition for measuring this stamp behavior.

First actual five helper observations passed (three accepted, two
precise errors as intended); fixture setup then failed on the existing
dev reference-tool dangling symbolic links. No Make stamp action was
executed at that point. Observer-only correction preserves those
links rather than traversing them when copying the dedicated fixture;
resume retains all five prior actual helper receipts and their real
final state, performs only the missing three Make invocations.

Actual focused completion PASS: retained genuine helper observations
publish absent0.022780545 s, identical0.022156610, changed0.020959399;
missing input rc1 0.038196791 and directory destination rc1
0.034354828, previous output/state retained. Only three missing
actual Make invocations: first three stamps1.151013626 s,
identical0.904399220 s (all exact inodes/mtime preserved), changed
compile flag0.875736016 s (only compile config changed, host/toolchain
inodes/mtime unchanged). Zero CXX object actions / zero links, no
previous helper rerun. Exact prior and completion raw preserved.
CP17 measurements remain unchanged; next necessary maintenance
will use actual corrected stamps so observed object invalidation
can be reported honestly, not a speculative speed estimate.

Actual following required joint source maintenance (not a no-op
baseline): exact 58 changed paths in the retained GCC16 configured
root; 295 genuine affected CXX and one link in 111.948199161 s,
34714096-byte producer. All three measured stamp inode/mtime/size
identities exactly unchanged before/after. Actual prior inventory
visible in .d: flat_map.h290 dependents, source_files.h42,
native_sdk_discovery.h3 (overlap possible). Thus no artificial
config invalidation; 414 of the prior 709 configured TUs were
not recompiled. Previous CP17 709+709 real costs remain unchanged.
One actual selected runtime install1.441989297 s. This is genuine
measured scoped maintenance work, neither a speculative speed
ratio on identical workloads nor a Native whole-product generation.
