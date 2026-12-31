# S40 G1: exact normal-region association

CP89 independently observed whole caller memory closure. CP90 associates
only the verified in-memory normal-result region identities with those exact
owner calls and guarded reads. Prior successful Program kernels now retain
their own actual numeric identities in owning results; no semantic pointer
crosses a source unit, no JSON is read, no code generation or analysis
acceptance changes.

The actual whole caller binding set supplies the 4 distinct owner slots,
8 actual call instances and 6 actual field read identities. For each
binding, require matching actual provider symbol and verified ordered
Store identities/widths/offsets/depths, actual tag accessor read at 16/1,
actual guard result tied to caller/slot/provider and tag call/read/polarity.
Exact value regions 0/8 and tag 16/1; exact error regions 0/1, 8/8 and
tag 16/1; no overlapping, tag/padding or broader substitutions. Match
each actual payload read to its exact provider Store identity, once
per owner, retain corresponding branch/read block. Require all four
owners, ten write regions including four tags, six read coverage rows.
No partially observed result on any mismatch. This is bounded association
on the known normal paths, not a generic initialized mask, lexical
lifetime, exceptional transfer, physical/external ABI or Strict admission.
Generic unknown local initialization, effects and mayUnwind remain
unchanged.

Host association unit uses explicit synthetic prerequisite results to
test the new composition kernel (prior real independent LowIR units
remain distinct): one positive plus 18 mutations. One actual matching
ordinary Program group metadata compile, consuming the real proof
results, no old physical/target/preflight replay.

Measured CP90: actual matching maintenance 1 CXX + link8.379425742s,
compiler37055672 B, selected install .670347088s / 37776420 B.
Actual native-program-normal-regions-unit host association test
compile/link1.582008449s, image35792 B, target rc0 .015222202s,
one synthetic positive and 18 mutation refusals. Actual new group
native-expected-normal-regions rc0 0.879315056s,
object4600 B/report144439 B, no diagnostics.
NormalRegions observed=true, failure=null, ownerCount4/regionCount10/
tagCount4/readCount6. Actual slots0/1 provider3, input calls1/15,
tag calls3/17, tag1, provider stores4(0/8) and6(16/1), return7.
Slots2/3 providers1/2, calls29/50, tag calls31/52, tag0, actual
stores6(0/1),7(8/8),9(16/1), return10. Actual tag accessor symbol5
load3, guard branches5/19/32/53. Exact caller reads9/23 map to
provider3 Store4, reads37/44 to provider1 Stores6/7, reads58/65 to
provider2 Stores6/7. All ten actual checked stored regions are distinct
within each owner; no padding observations, and no generic initialized
mask. Report complete=false, generic initialization unsupported and
four mayUnwind calls unchanged. No target/physical/preflight replay,
no exceptional/lexical/ABI/Strict admission.
