# Built-in Cpp2 frontend

Cpp2 is a required CXC frontend component. CX locates it in the selected host
CXC SDK; users do not install a separate translator or select one through PATH.
It translates the CX-owned `cx.cpp2/1` dialect to standard C++. The same CXC
Strict compiler then checks the generated C++, which can call and be called by
ordinary C++ through the target's existing ABI. This is not direct Cpp2 codegen.

The allowlisted fork source, public support headers, original license and
provenance are in `sdk/frontends/cpp2`. `source.json` pins every input, including
`.h2`, `.info` and license files. No network is needed to build this component.
The source has inherited upstream and CX-fork revisions; its installed version
is the main CXC SDK version, not an independently upgraded extension version.

The fork revision identifies the base tree. The vendored `source/cx_language.h`
also preserves the consumed state of an `out` argument on exceptional return.
`localChanges` records its base digest and `files` pins the effective bytes.
`sdk/tests/cpp2_out_exceptions.py` exercises the normal, exceptional,
reassignment and nested move paths for the hosted translator.

The root CX workspace includes the internal `cxc-cpp2` target. Normal
`sdk/bootstrap.py` generations compile it alongside the driver, native engine
and runtime using C++29 plus the workspace's experimental profile. Generation
products are installed before the final SDK inventory is written. The C++-only
seed never consumes an old Cpp2 translator, avoiding a bootstrap dependency cycle.
The stage-zero Linux and Windows build scripts also build the component.

For a developer rebuilding the component inside a private SDK from this source:

```sh
python3 -I sdk/cpp2_component.py build --prefix /path/to/private-sdk \
  --compiler /path/to/private-sdk/bin/cxc --host linux
python3 -I sdk/describe_sdk.py /path/to/private-sdk
python3 -I sdk/cpp2_component.py verify --prefix /path/to/private-sdk --current
python3 -I sdk/tests/cpp2_component.py --prefix /path/to/private-sdk --json inventory.json
python3 -I sdk/tests/cpp2_forwarding.py --cxc /path/to/private-sdk/bin/cxc --json forwarding.json
```

The installed contract is `share/cxc/cpp2.json` (`cxc.cpp2.v1`): language,
revision, main CXC version, relative executable and include paths, input hashes,
source-manifest hash and a canonical source/target recipe with mandatory flags.
Producer identities, complete effective commands, source/object/product hashes
are stored in the external `cxc.cpp2.build-receipt.v1` receipt, never in the SDK
payload. The installer checks the live receipt against the successful CX target
and real files before sealing. Bootstrap preserves it in each generation proof;
stage zero keeps it and the observed object in a new directory beside the SDK
(or writes a new explicit `--json` receipt outside the SDK). This retains both
producers while allowing complete SDK trees to compare byte for byte.

The executable is
`libexec/cxc/cppfront` (`cppfront.exe` on Windows); support files are under
`include/cxc/cpp2`; the license is `share/cxc/licenses/cppfront-LICENSE`.
`share/cxc/sdk.json` must seal the component manifest and all its files. A
compiler-only prefix without this component is not a complete current SDK.
Cross compilation uses a translator runnable on the host, then the selected
CXC target backend; the target PE translator must not run on Linux.

### Native scalar translation and interpretation

The CXC native frontend can consume cppfront-generated scalar C++ using the
SDK's explicit native core support profile. In a source build, supply the
runtime include directory, preinclude `cx/cpp2_native_core.hpp` and include
the normal cppfront support directory. The profile supplies Cpp2 const
by-value `in` for built-in scalar and pointer parameters. Class values,
ownership helpers, deferred initialization and general library facilities
use the full hosted support profile.

The native test translates a Cpp2 function and writes its physical source map,
then creates ordinary native editor facts and executes the generated source
through CXC's interpreter.

The forwarding regression validates typed standard `move`/`forward` identities,
known single-write summaries and empty generic UFCS lambdas. Runtime-conditional
writes, captures, effectful closure factories and unresolved receivers stay
conservative. A deferred void-template summary can still require a narrower
helper; this change does not claim a complete lifetime proof for all C++.

For a maintainer reproducibility check, retain two genuine successful CX build
capture records (`command`, `cwd`, `exitCode`, `stdout`, `cxBefore`, `cxAfter`)
from different frozen CX producers. Use fixed `SOURCE_DATE_EPOCH=1797120000`,
`TZ=UTC`, `LC_ALL=C`, `LANG=C`, as the official bootstrap does. Then run:

```sh
python3 -I sdk/tests/cpp2_reproducible.py --build-a a.json --build-b b.json \
  --prefix /path/to/frozen-sdk --work /path/to/new-work --json comparison.json
```

The check creates two new SDK snapshots, preserves both complete receipts,
compares every tree entry without excluded metadata paths, verifies main SDK
and component bytes, and rejects forged tool/object/product evidence. It also
checks that the input SDK remains unchanged. Windows reproducible link options
are supplied by CX's `native.reproducible` handling; the target does not duplicate
restricted driver flags in its public `link` list.
