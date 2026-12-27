# S40 G1: exact normal guard-edge prerequisite

CP87 actual selected accessor and owner bindings passed, but normal
result transfer additionally needs real CFG/SSA and exhaustive caller
memory proof. This checkpoint is only the former. No region initialized
mask, transfer, generic init/effect/unwind change or Strict admission.

The exact existing numeric Program provider call, tag call and fixed
field-read identities plus selected source guard and observed provider
normal tag and actual accessor proof are required. Independently reconcile
every placed caller instruction and ordinary CFG predecessor edge against
actual block terminators, with bounded body and successful actual CFG,
dominance and use-def results. Provider and tag must be in same normal
block and in actual order. Actual selected U8 result sole SSA use must be
the exact Eq-zero Compare then sole-use Branch for value, or direct
Branch for error. The source-required tag polarity selects the actual false
continuation, whose only predecessor is the guard block; it must dominate
the actual read. Independently search for any entry-to-read path avoiding
that specific edge; refuse if found even if a stale dominance row claims it.
No handler/cleanup path permitted by existing real exception observations;
provider calls may still unwind and no exceptional transfer is asserted.

Actual CP87 caller CFG19 / edges24, value tags3/17 expected compare4/18
then branch5/19, error tags31/52 direct branch32/53. Matching one new
ordinary group metadata-only compile requires all six guard-edge rows,
four unique actual guard sites; host two bounded real LowIR guard shapes
and 11 mutation refusals through actual CFG/SSA/dominance helpers. No
previous physical/preflight/link/target replay, no complete lifetime,
same-program initialization or ABI proof yet.

Measured CP88: actual matching maintenance 1 CXX + link7.711767461s,
compiler37018440 B, selected install .631117764s / 37738310 B.
Actual host native-program-guard-edge-unit compile/link4.056486994s,
image1330224 B, target rc0 .023922750s, 2 positive and 11 mutation
controls passed. Actual selected metadata-only group
native-expected-guard-edge rc0 .908643735s, ELF4600 B/report142234 B.
All six actual rows observed=true, failure=null. Caller symbol4
actual CFG19 blocks/24 edges; owner0 branch5 compare4 from0 continuation3
readBlock3 (read9); owner1 branch19 compare18 from4 continuation7
readBlock7 (read23); owner2 direct branch32 from8 continuation12,
readBlocks12/11 (reads37/44); owner3 direct branch53 from13
continuation17, readBlocks17/16 (reads58/65). Actual normal tag/provider
bindings retained, report complete=false, generic all five initialization
unsupported and four may-unwind result calls unchanged. No new link/target
or previous controls replay. This is guard-edge observation, not region
initialization/lifetime, external ABI or Strict admission.
