# CXC

[0.1.0-m2 source-development milestone and handoff](docs/milestones/0.1.0-m2-handoff.md) · [Release notes](docs/milestones/0.1.0-m2-release.md)

[Project](https://trotsky1997.github.io/CXC/) · [Handbook](https://trotsky1997.github.io/CXC/guide/) · [中文文档](https://trotsky1997.github.io/CXC/zh/guide/) · [Mintlify source](manual/) · [CX](https://github.com/trotsky1997/CX)

CXC is the compiler shipped with [CX](https://github.com/trotsky1997/CX). It builds C++23 projects by default. A project can select C++26 or the C++29 working profile and opt into individual experiments.

Cpp2 is built into the CXC project and complete SDK. CX locates the private frontend and its support files in the selected CXC toolchain, translates to standard C++, then uses CXC Strict. Read [the built-in Cpp2 guide](manual/cpp2.mdx) or [中文说明](manual/zh/cpp2.mdx); no separate frontend installation is required.

## Run a small program

Use `bin/cxc` from a hosted SDK. On Windows use `bin\cxc.exe`.

```cpp
// answer.cpp
#include <print>
constexpr int answer(int n) {
    return match (n) { case 0 => 42; case _ => 1; };
}
static_assert(answer(0) == 42);
int main() { std::println("{}", answer(0)); }
```

```sh
cxc --version --json
cxc -std=c++29 --experimental=pattern-matching answer.cpp -o answer
./answer
cxc --print-plan --json -std=c++29 --experimental=pattern-matching answer.cpp
```

`match` here is an experiment. To require the same behavior inside a CX project, add `cpp = 29` in `[package]` and `proposals = ["P2688R7"]` in `[requires]`. Verify with `cx capabilities --probe P2688R7 --json`.

## What runs

| Selection | Code path | Useful for |
| --- | --- | --- |
| `--backend=native` | The cppgm fork inside CXC | Native syntax, type, semantic and LowIR dumps, the internal linker and the inherited targets |
| `--backend=gcc` | The patched GCC 17 driver linked into CXC, its C++ frontend and the CXC standard library build | Hosted C++23/26/29, modules, reflection, contracts and the experiments below |
| `--backend=auto` | Resolves the engine before compiling | Normal builds use the hosted path. Native-only options such as `--emit-lowir` select the cppgm engine. |

Both engines enter through [the same driver](dev/cxc.cpp). The linked GNU driver still starts its own compiler passes, assembler and linker processes. `cxc-native` is an independently built executable for the cppgm engine. In the native engine `-std=c++29` selects a smaller dialect. The hosted implementation is required for full standard-library programs. See [the profile and current limits](sdk/PROFILE.md).

## Build from source

```sh
# Fast native engine build
make -j4 cxc
dev/cxc --version --json

# Complete hosted SDKs built on x86-64 Linux
JOBS=6 bash sdk/build-linux.sh /var/tmp/cxc-build
JOBS=6 bash sdk/build-windows.sh /var/tmp/cxc-build
```

The hosted scripts pin GCC source and Windows cross-build inputs by SHA-256. Build dependencies, paths, tests and instructions for offline use are in [SDK builds](sdk/BUILD.md). The [test runner](sdk/tests/run.py) exercises acceptance, deliberate diagnostics, generated code, cross-unit semantics and module visibility.

## Self-hosting

The [CXC workspace](cx.toml) and [CX workspace](https://github.com/trotsky1997/CX/blob/main/cx.toml) both require the CXC C++29 preview profile. The release bootstrap uses CX for every project target. CXC compiles the native frontend, hosted and native drivers and [three runtime archives](manual/runtime.mdx). Both the build tool and compiler change over to the first generation for the second build.

```sh
cd ../CX
python3 -I tools/self_host.py --cx "$CX" --cxc "$CXC_HOME/bin/cxc" \
  --cxc-source ../CXC --out build/pair --test -j 4
python3 -I ../CXC/sdk/release.py --cx-source . --host build/pair --out ../cxc-release
```

[Bootstrap instructions](sdk/BOOTSTRAP.md) cover native cppgm inception, Windows and Linux hosted driver rebuilds, and the complete Linux build of GNU passes and runtime libraries. The checks preserve the identities of external inputs and require both generations to produce matching outputs.

## Lineage and source

This repository is a fork of [vishvananda/cppgm](https://github.com/vishvananda/cppgm/tree/4ce048f93c9e00461b22ef3942136948da35275e). Its original [README](README.cppgm.md), [authors](AUTHORS), [course materials](ROADMAP.md), [license](LICENSE) and [notice](NOTICE) remain available. CXC keeps the native compiler in `dev/` and the hosted source transformations in `sdk/`. The hosted build incorporates GNU components and additional libraries under their own licenses. Read [component and redistribution notes](sdk/SOURCES.md) before redistributing a build.
