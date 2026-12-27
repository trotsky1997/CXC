# S40 G1 current cppgm explicit process status

Actual selected CP144 original cppgm after the constraint observation
equality correction crossed that header frontier and reached body
cppgm.cpp:163:78, undeclared name; the exact diagnostic range covers
EXIT_SUCCESS. The selected finite freestanding cstdlib header
declares neither EXIT_SUCCESS nor EXIT_FAILURE. These actual source
tokens are process statuses of the original cppgm tool, not missing
runtime calls. The existing Linux CLI contract is success0 and
ordinary failure1, with separate CPPGM_EXIT_INTERNAL_ERROR unchanged.

Use tool-owned named integer statuses in the original cppgm source.
Replace the exact 6 success and 39 failure occurrences only,
and retain every original return/control-flow condition. No standard
macro facade, no SDK compatibility change. Prior actual counted
FILE/output fixture already passed all six input shapes and interactive
reply-before-EOF, and its source remains unchanged. No successful
fixture replay. Exactly one causal current original compile using
actual configured -Dmain=cxc_native_main and existing matching CP144
producer; preserve first true diagnostic or actual emitted ELF/inputs.
No link, target, global Strict or whole compiler claim. Actual selected current CP144 original compiler rc1 after
7.691560094 s, prior EXIT status frontier crossed. Genuine body
diagnostic cppgm.cpp:562:27, no member of that name (compiler stderr
111 bytes, no object), no link or previously successful fixture replay.
Raw work/cp166-current-original-cppgm-status-native/receipts.
