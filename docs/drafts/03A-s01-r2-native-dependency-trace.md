# S01-r2 CXCfronted physical preprocessing and dependency evidence

Run the existing physical-header, macro-header and P1689 CLI fixtures
against the **actual S01-r2 independent CXCfronted** with
`--compiler /absolute/path/to/cxc --native-only`. This selects only the
Native request/producer; the old optional GNU comparisons remain historical
comparative tests and are not Native acceptance.

- Physical selection: source #line remapping does not alter real quote
  lookup; quote and angle scopes, absolute header and macro include
  produce exact physical depfile paths. Independently run the actual
  native program with the selected definitions.
- Macro header spelling: raw macro-expanded header spelling is retained;
  the escaped decoy is not selected. A raw string literal in the include
  position is rejected; inspect actual depfile and executable.
- P1689: six real one-TU preprocess/depfile/report invocations distinguish
  ordinary, module interface, partition and consumer dependency syntax.
  Five output aliases cannot replace source/header/preprocessed/depfile/
  target paths. These are syntactic dependency observations only:
  a scanner is not a BMI producer or semantic module loader.

Use the final exact linked native compiler; no additional compiler rebuild
or GNU/Clang frontend is required for these fixtures.

Actual final exact Native-only invocation: all three independent scripts
returned 0, six P1689 Native CXCfronted requests and five output alias
protections; real physical #line/quote/angle/absolute selected paths and
linked executable; real raw macro include spelling/decoy/depfile and
linked executable. The Native-only path executes no GNU compiler.
