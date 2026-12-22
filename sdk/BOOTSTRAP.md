# Rebuilding CXC with CXC

The compiler has two code paths. Compare each one with a clean second generation. A third build includes the GNU passes and target runtime. Keep the reports separate so consumers know exactly which code the seed produced.

## Native cppgm frontend

On an x86-64 Linux host build the tools and use the generated `cppgm` for the PA35 self-host ladder. These targets use the original C++11 profile. The host supplies its header configuration, assembler and final link.

```sh
make -j4 CXX=g++ CPPGM_HOST_CXX=g++
make -C pa35 -j4 test-through-pa5 CXX=../dev/cppgm CPPGM_HOST_CXX=g++ \
  INCEPTION_BUILD_JOBS=4 INCEPTION_OBJECT_BUILD_JOBS=4 INCEPTION_OBJ_ROOT_BASE=../obj/self-1
make -j4 inception CPPGM_HOST_CXX=g++ INCEPTION_BUILD_JOBS=4 \
  INCEPTION_OBJECT_BUILD_JOBS=4 INCEPTION_OBJ_ROOT_BASE=../obj/self-1
sha256sum obj/self-1/bin/selfhost/cppgm-self obj/self-1/bin/inception/cppgm-inception
```

PA35 compares each rebuilt object and both linked compilers. See [the assignment ladder](../TESTING_AND_REFERENCES.md) for the supported subset and the difference between self-hosting and language tests.

## Reproduce CXC through CX

Use the [joint build](https://github.com/trotsky1997/CX/blob/main/docs/bootstrap.md) to create a distribution. It builds both tools with the first pair and verifies every second-generation object and product. Run the following narrower comparison for compiler development. Use a [complete SDK](BUILD.md), native Python 3.11 or newer and an installed CX.

```sh
export CX=/path/to/cx
export CXC_HOME=/path/to/cxc
python3 -I sdk/bootstrap.py --cx "$CX" --sdk "$CXC_HOME" \
  --out /var/tmp/cxc-drivers -j 4 --test
```

On Windows use native PowerShell with paths to the Windows versions of both tools.

```powershell
python -I .\sdk\bootstrap.py --cx .\cx-sdk\bin\cx.exe --sdk .\cx-sdk\lib\cxc --out .\rebuilt -j 4 --test
```

The [root workspace](../cx.toml) declares nine packages. The `cxc` and `cxc-native` drivers share the `libcxc` engine and `cxclinker`. The linker package implements native backends. The hosted GNU path still uses the target linker and tools in its distribution. The other five packages supply the freestanding archives for user programs.

| Package | Role |
| --- | --- |
| `cxlibc` | C memory, allocation, string and termination functions |
| `cxlibcpp` | C++ allocation operators, library support and condition variable queues |
| `cxcabi` | Initialization guards, lifetime hooks, teardown and TLS callbacks |
| `cxcrt` | Startup, threads, integer helpers and operating system primitives |
| `cxcunwind` | Stack capture for diagnostics |

The separate CX workspace links `cxrt` and `cxabi` into the CLI. The installed public headers and module sources participate in the comparison. Run `python3 -I sdk/verify_workspace.py` to check the [engine](packages/libcxc/cx.toml) and [linker](packages/cxclinker/cx.toml) sources against the course Makefile. This comparison is independent of the release build.

For each generation CX runs `build --workspace --release --offline --rebuild --compiler cxc --json`. The script checks the compiler identity, sources, link order, C++29 dialect and experimental flags on every unit, then installs the products into a fresh SDK. Compare `bootstrap.json` and the second-generation `tests.json`. The hosted passes and GNU link inputs come from the seed in this comparison.

## Rebuilding the GNU passes as well

The full Linux bootstrap uses CXC as the host C++ compiler and the seed GCC as the host C compiler. Each generation rebuilds the GNU C and C++ compilers, LTO, runtime libraries, the patched standard library, both CXC drivers and the native engine. The source archive is verified before use. The new compiler builds the second generation from the same patched sources with a new object directory.

```sh
python3 -I sdk/bootstrap_full.py --cx "$CX" --sdk /var/tmp/cxc-17/linux/stage/opt/cxc \
  --work /var/tmp/cxc-full --archive /var/tmp/cxc-17/distfiles/gcc-17-20261213.tar.xz \
  -j 6 --test
```

Use `--resume` with the same paths to continue an interrupted build. The work root must be outside this repository. Both generations copy their respective producers to the same stable path. GNU includes the linker command in its compiler checksums. Both generations also use the same configure location in succession because GNU embeds the configuration command. Each finished build, including objects and the staged SDK, moves to `generation-1` or `generation-2`. No objects from the first build enter the second.

The report `bootstrap-full.json` names the host tools and libraries outside this comparison. Its `artifacts` maps cover the compilers, passes, selected tools, startup objects and selected libraries. Compare these files by SHA-256. The script keeps all differences, exits with a failure on a mismatch, and runs the requested tests even if artifacts differ. It does not assert byte equality for every installed file or archive. The Windows cross-build has its own [input manifest](windows-sources.json). Run the hosted bootstrap on a Windows machine to test that build.

## When a seed is out of date

The joint build checks `share/cxc/gcc-source.json` against `sdk/gcc.lock.json` and every `sdk/patches/*.patch` and `sdk/gcc/*.inc`. It also checks `share/cxc/library.json` against the header generator, the pinned vendor trees, local standard library headers and generated outputs. The driver link inputs and actual compiler pass are hashed separately. Each generation records the same four digests under `hosted`.

If a compiler pass or an installed adapter changes, rebuild the hosted SDK from the matching checkout. An older seed can build a new GNU generation in an isolated full bootstrap. Editing an inventory cannot regenerate its compiler or headers. The digests detect drift between trusted inputs and outputs. They do not authenticate the publisher of a seed.

## Packaging Windows evidence on Linux

`sdk/release.py` reads the original joint-build records through the CX verifier.
When the records contain Windows drive paths, explicitly map each drive to its
existing local directory. The paths in the receipts and recorded commands stay
unchanged. For example, on a WSL host where `C:` is mounted at `/mnt/c`:

```sh
python3 -I sdk/release.py --host /path/to/verified-windows-pair \
  --cx-source /path/to/CX --out /path/to/new-release \
  --windows-drive C=/mnt/c
```

Repeat `--windows-drive D=/path/to/d-drive` for another drive. Mapping roots must
be existing canonical directories. There is no implicit `/mnt/c` fallback.
Unknown drives, UNC and drive-relative paths, traversal and indirect paths are
rejected. The same live producer, source-tree, object, product and command
checks still apply; mapping does not substitute new evidence or attest a new
build. Native Windows packaging uses its original absolute paths by default.
The selected CX checkout must provide the matching `--windows-drive` verifier
API. Keep the producer files and the source checkout used by the joint build
available until verification and packaging complete.
