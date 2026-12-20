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

- `python3 sdk/tests/run.py --cxc dev/cxc --native-only --opt=-O2` runs only native cases.
- `--match 'private-|concept-module'` selects tests by a regular expression. Each case has a private working directory and timeout. Reports include the executable digest, expected outcome, status and elapsed time.
- `make test-report`, `make test-debuginfo` and `make test-harness` exercise the upstream compiler. See [upstream testing](../TESTING_AND_REFERENCES.md).
- `cx capabilities --list --json` lists CX's small project probes. `cx capabilities --compiler cxc --json` runs them. A successful probe describes execution of that specific program, not complete coverage of an entire paper.
