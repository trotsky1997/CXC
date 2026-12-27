# S40 G1 source-owned target parser list declaration

The actual previous current target::parse source (1,875 bytes) was
refused at target.cpp:8:2, std::initializer_list used without its
declaration. The same current selected CP144 SDK physically supplies
freestanding-headers/include/initializer_list (1,252 bytes), whose
real class template declares const element backing array descriptor
first/count, typed begin/end, and no public raw-view constructor.
Both actual nested range-for brace-list declarations need this named
standard declaration. Include it directly in the consuming source,
with no algorithm, overload, flags, SDK provider or behavior changes.

The actual causal compile-only observer now requires the selected
initializer_list file's physical input identity and extent in addition
to actual strong target::parse, typed/dependency/diagnostic and ELF
evidence if accepted. A further genuine refusal stops with preserved
diagnostics. Prior accepted native::parse_target object is retained,
not replayed. No link/target or global Strict claim; actual selected CXC accepted,
rc 0, 0.906128659 s, 32,224-byte ELF64 x86-64 relocatable. Actual
strong requested target::parse symbol, 39 physical input identities,
98,723 input bytes, 270 probes; the exact selected initializer_list
1,252-byte declaration was an actual physical input. Nine actual
imports, only selected runtime names (EH dispatch/top, free, malloc,
memcmp, memcpy, memmove, memset, strlen), no new project symbol.
No other compile, link/target or replay. Raw
work/cp160-current-target-parse-include-native/receipts.
