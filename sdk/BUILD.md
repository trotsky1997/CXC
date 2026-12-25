# Building a CXC SDK

## Build host

Use a Linux x86-64 host with a case-sensitive filesystem, a recent GNU C and C++ compiler, GNU Make, GNU binutils, GNU tar, patch, diffutils, sed, a POSIX awk, bash, Perl, Python 3.11+, xz, zstd, rsync, flex, bison and texinfo. The host needs headers and libraries for GMP, MPFR, MPC, zlib and zstd, plus the system C development tools. curl is used on a missing archive. The validated build host is Arch Linux under WSL2. The build outputs are Linux x86-64 and native Windows x86-64 UCRT executables.

Use a long-lived, local work directory outside the source tree. GCC's build system needs paths without whitespace. A clean directory per compiler or patch revision prevents mixing artifacts. Neither script installs into the host's `/usr`. Set `JOBS` to control the memory load.

```sh
work=/var/tmp/cxc-17
JOBS=6 bash sdk/build-linux.sh "$work"
sdk="$work/linux/stage/opt/cxc"
"$sdk/bin/cxc" --version --json
python3 sdk/tests/run.py --cxc "$sdk/bin/cxc" --jobs 4 --opt=-O2 --json linux.json
```

The Linux SDK uses the host's system C library, C headers, assembler and linker. Its driver and C++ runtime live under the SDK prefix. Host-side compiler processes also require the math and compression libraries above. Use the CX distribution for an isolated user-space toolchain.

```sh
JOBS=6 bash sdk/build-windows.sh "$work"
# Transfer the complete windows/prefix directory to Windows.
(cd "$work/windows/prefix" && tar -cf "$work/windows-sdk.tar" .)
```

The Windows build first builds a GNU cross compiler and target libraries, then a Windows-hosted compiler. Its SDK includes the matching headers, tools and runtime. MinGW-w64 and UCRT define the ABI. Run the tests on real Windows using a native Python interpreter.

```powershell
New-Item -ItemType Directory -Force .\sdk-win | Out-Null
tar.exe -xf .\windows-sdk.tar -C .\sdk-win
.\sdk-win\bin\cxc.exe --version --json
python .\sdk\tests\run.py --cxc .\sdk-win\bin\cxc.exe --jobs 4 --opt=-O2 --json windows.json
```

## Cross-compile Windows programs on Linux

Keep the work directory from `sdk/build-windows.sh`. It contains the Linux-hosted target passes, the matching import libraries and the Windows compiler build. Point `pair` to a Linux [joint bootstrap](BOOTSTRAP.md) with `bin/cx` and `lib/cxc/bin/cxc`. Use a distinct output folder for the Linux-hosted driver.

```sh
python3 -I sdk/cross_driver.py --work "$work" \
  --cx "$pair/bin/cx" --sdk "$pair/lib/cxc" --out "$work/driver"
python3 -I sdk/package_mingw.py --work "$work" \
  --driver "$work/driver" "$work/windows-x64-gnu"
"$work/windows-x64-gnu/bin/cxc" --version --json
```

The `sdk/mingw/cx.toml` application links the configured GNU cross driver inputs. The script builds it twice with CX and the same native CXC compiler in two separate directories. It compares the producer, options, object and executable hashes. Both passes target Windows. The resulting driver cannot compile a new Linux-hosted driver, so the Linux self-host chain remains the source of the producer. The cross driver only accepts the hosted engine. Its default executable link selects static C++ and compiler runtimes. It uses MinGW-w64 and targets the Windows UCRT ABI.

The pack includes target headers, import libraries, runtime DLLs, GNU tools, standard and CX module sources, and the `cxlibc`, `cxlibcpp`, `cxcabi`, `cxcrt` and `cxcunwind` archives built by the cross driver. Inspect `share/cxc/cross-driver.json` and `toolchain.json` before release. The driver runs on Linux x86-64 and uses the host libraries listed above or the CX Linux SDK. To publish both products with a common identity, pass `--mingw "$work/windows-x64-gnu"` to the CX Linux release script using the same `--host "$pair"`.

For an isolated test, use the CX source tree and the complete Linux SDK. Supply the expected SHA-256 from the trusted producer or release manifest.

```sh
python3 -I tests/mingw.py --cx "$sdk/bin/cx" \
  --pack "$work/windows-x64-gnu" --sha256 "$digest" --work "$work/tests" \
  --modules --generators --execute
```

The `--execute` switch requires working WSL interop or `CX_WINDOWS_RUNNER` set to an absolute executable path. Omit it on a build-only machine. Set `CX_WINDOWS_RUNNER=none` to exercise that case on WSL.

## Bootstrap

[Rebuild CXC with itself](BOOTSTRAP.md) to compare two generations of the native engine, hosted driver or full Linux toolchain. `share/cxc/sdk.json` records the platform, CXC version and key file digests. Use the prefix with CX's `bootstrap.sh --cxc` or `tools/build_windows.ps1 -Cxc`. Both packaging scripts require `--host` pointing to a verified [joint CX and CXC build](https://github.com/trotsky1997/CX/blob/main/docs/bootstrap.md).

## Offline inputs

Both scripts accept a second argument naming the unmodified `gcc-17-20261213.tar.xz`. The expected digest is `ac3fcd81d22070cd870548d6b9cac088bd7b535378b0433c5c9abf18b4eb9bce`. Alternatively put this archive under `WORK/distfiles/`. For Windows also place each named package in [windows-sources.json](windows-sources.json) under that same directory. Hash mismatches stop the build. For a source-only preparation run use

```sh
python3 -I sdk/prepare.py --src "$work/gcc" --archive "$work/distfiles/gcc-17-20261213.tar.xz"
python3 -I sdk/install_support.py
```

Every patch is applied in filename order with fuzzy matching disabled. A source record in `share/cxc/gcc-source.json` identifies the archive, patches and C++ frontend extensions. `share/cxc/licenses/sources.json` pins the supplemental header trees. `lib/cxc-bootstrap/inputs.json` records the ordered cppgm compilation units and the GNU link inputs used when rebuilding the driver. A fresh extraction into a separate work directory also checks that no editing of a previous GCC checkout was necessary.

## Checking a build

Run the safety and integer decision suites against a hosted compiler. Use a new file name for each report.

```bash
python3 -I sdk/tests/safety.py --cxc /path/to/cxc --cpp 29 --json safety.json
python3 -I sdk/tests/portable.py --cxc /path/to/cxc --cpp 29 --json intervals.json
```

The second suite generates guards over 32-bit integer ranges and checks each result against exact integer calculations. It also checks that CXC counts accepted expressions and excludes rejected ones in the portable report.

- `python3 sdk/tests/run.py --cxc dev/cxc --native-only --opt=-O2` runs only native cases.
- `--match 'private-|concept-module'` selects tests by a regular expression. Each case has a private working directory and timeout. Reports include the executable digest, expected outcome, status and elapsed time.
- `make test-report`, `make test-debuginfo` and `make test-harness` exercise the upstream compiler. See [upstream testing](../TESTING_AND_REFERENCES.md).
- `cx capabilities --list --json` lists CX's small project probes. `cx capabilities --compiler cxc --json` runs them. A successful probe describes execution of that specific program, not complete coverage of an entire paper.

## Rebuilding and testing Unicode data

The native lexer reads generated tables in `dev/src/support/unicode`. Normal builds use those files offline. To reproduce them, set `ucd` to `contrib/unicode` in the locked compiler snapshot and `aux` to a directory holding [DerivedName.txt](https://www.unicode.org/Public/18.0.0/ucd/extracted/DerivedName.txt) and [NormalizationTest.txt](https://www.unicode.org/Public/18.0.0/ucd/NormalizationTest.txt) from Unicode 18.0.0. The generators check input digests. Omit `--check` to regenerate the tables.

```bash
python3 -I scripts/generate_unicode_identifier_data.py "$ucd" --check
python3 -I scripts/generate_unicode_names.py "$aux/DerivedName.txt" "$ucd/NameAliases.txt" --check
cxc --experimental -O2 -Idev/src sdk/tests/unicode18.cpp dev/src/support/unicode/identifier.cpp -o check-ucd
./check-ucd "$aux/NormalizationTest.txt" "$ucd/DerivedCoreProperties.txt" "$ucd/PropList.txt" "$aux/DerivedName.txt" "$ucd/NameAliases.txt"
```

The checker compares all five normalization columns per row. It reads the expected identifier flags and character names directly from the reference files. The compiled lookup uses groups of 32 names with shared prefixes and handles ideographs by their assigned ranges. See the [Unicode license](../dev/src/support/unicode/LICENSE-UNICODE.txt).

### Deliver a closed Hosted GNU module pack
Run `python3 sdk/hosted_module_pack.py install build/artifacts.json prefix/my-library` after compiling the producer. The build specification contains `identity` (compiler version, target triple, dialect and ABI profile), and `units` with a stable relative `id`, `object`, and a real single-rule `p1689` report emitted by this SDK’s GNU producer (`-fdeps-format=p1689r5`, document version/revision 0/0). A named provider also supplies its exact `cmi`. Paths are relative to the specification's directory. Include every partition and implementation TU; install into a new pack directory. Use `identity --cxc /path/to/cxc --dialect c++23 --abi PROFILE` to probe the actual CXC driver version, GNU frontend version, and native target. Select the ABI profile for the actual ABI-affecting flags, not the output directory name.

At the consumer, pass that same identity to `python3 sdk/hosted_module_pack.py consume /relocated/pack /work/new.map --cxc /path/to/cxc --dialect c++23 --abi PROFILE`. Compile with the returned `compileFlags` and link with `linkFlags` and all returned `linkObjects`. Add ABI-affecting project flags for the declared ABI profile to both steps. The mapper must be new and outside the read-only package. A GNU CMI is compiler-specific; do not move it between toolchain configurations. See the [GNU module mapper](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Module-Mapper.html) and [compiled module interface](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Compiled-Module-Interface.html).
