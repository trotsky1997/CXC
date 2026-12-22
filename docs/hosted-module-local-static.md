# Imported function-local static linkage

The hosted GNU frontend restores normal local-static COMDAT linkage when a
new function-local static declaration is read from a BMI. The existing
`maybe_commonize_var` implementation chooses the target representation. The
restore is restricted to static `VAR_DECL`s with a function scope and an
already vague-linkage function context. Ordinary globals and non-vague local
statics do not enter this path. This does not suppress duplicate definitions
or turn ill-formed global definitions into inline entities.

The declaration flags in a BMI include `DECL_COMDAT`, but not the symbol-table
COMDAT group required by COFF. A module-only consumer of an exported template
using `std::get` previously emitted the inline helper's local reasons array in
ordinary `.rdata`, while the producing module used its COMDAT section. The
linker correctly rejected these conflicting representations. The declaration
reader, not the uncontexted-tree reader, owns these imported local variables.
The patch does not change the BMI format, library headers, linker options, or
safety rules.

The focused regression uses one variant module and one importing ordinary TU;
valid `std::get<int>` operations are linked and run. It also preserves distinct
non-vague local-static identities in module/text TUs and requires the linker to
reject conflicting ordinary globals. That ill-formed control is never run.
The raw-pointer identity control uses legacy mode because it checks C++ linkage,
while the variant consumer and duplicate-global compilation use Strict.

```sh
python3 -I sdk/tests/module_local_static.py --cxc /absolute/sdk/bin/cxc \
  --work /new/owned/directory --json /absolute/report.json
```

The default focused profiles are C++23 and the six-flag C++29 profile. The
hosted test runner registers this as `driver/module-local-static`. A targeted
hosted frontend increment and these checks are not a whole GNU engine rebuild,
bootstrap proof, complete-standard claim, or a replacement for release gates.
No `dev/` compiler or architecture implementation is changed by this patch.
