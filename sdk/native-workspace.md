# CXC native workspace and runtime SDK assembly

The native operation executes CX against this repository's actual workspace:

    python sdk/build_native_workspace.py native --cx /path/to/cx --cxc /path/to/cxc --target linux-x64 --release --prefix /existing/output/new-runtime-sdk

For Windows x64 GNU products select windows-x64-gnu. The optional --triple argument requires an exact reported target triple: x86_64-pc-linux-gnu or x86_64-w64-mingw32. The optional --report argument writes this invocation's result to a new JSON file. --artifacts is an alias for this report output; it no longer supplies a handwritten input-path map.

CX runs build --workspace --json. Its native artifactReport uses format cx-build-artifacts/1 and identifies the workspace, target, triple, configuration and actual linked products. Each runtime archive must identify its workspace component, package/version, source directory, target role and completed link result. Package ownership comes from cx.toml and the sdk/packages member manifests. Ordinary-file paths are consumed directly from the report.

The five runtime components are cxlibc, cxlibcpp, cxcabi, cxcrt and cxcunwind. Assembly installs their archives to lib/gcc/TRIPLE/17.0.0, public CX headers/modules to include/c++/17.0.0/cx and standard overlays to include/c++/17.0.0/cxlib. No-suffix headers such as cstdio and chrono retain their standard names. A bundled GCC17 bits/chrono.h receives the explicit native clock binding when that underlying header is present.

The caller supplies a new prefix whose parent exists. Existing prefixes, symlinks, reparse points, mixed targets/configurations and ambiguous components are refused. Copies are staged beside the requested prefix, and the completed directory is committed after all components and headers are installed. The local receipt is share/cxc/native-runtime-sdk.json. A separate report-write failure retains the assembled prefix and includes that usable result in the error response.

This assembly scope is the standalone runtime SDK layer. GNU frontends, underlying standard headers and other hosted toolchain assets remain explicit seed inputs. The receipt records that boundary; the operation does not claim to reconstruct a complete GNU-based compiler distribution.

The independent seed operation preserves the explicit GNU-family compiler boundary:

    python sdk/build_native_workspace.py seed PREFIX GNU_COMPILER TRIPLE ARCHIVER

The previous four-position seed invocation remains accepted. The native operation does not invoke the seed loop or the old bootstrap/self-host workflows.

Unit sources in tests/native_workspace_assembly.py use predefined archive payloads and a mocked CX process. They cover actual command arguments, ownership and target selection, partial or absent products, existing-prefix refusal, staged-copy interruption, report-write failure and SDK header/overlay placement. The basic_math runtime cases are registered as cxlibc-basic-math in the SDK fixture runner.
