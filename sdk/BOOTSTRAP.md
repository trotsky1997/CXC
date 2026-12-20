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

## Hosted driver and native frontend

Start with a [complete SDK](BUILD.md). The same Python program works on Windows x64 and Linux x86-64. Use native Python 3.11 or newer. Select a new directory on a local executable filesystem, outside the seed. On Windows use a short work path with long paths enabled.

```bash
python3 -I sdk/bootstrap.py --sdk /var/tmp/cxc-17/linux/stage/opt/cxc \
  --out /var/tmp/cxc-drivers -j 4 --opt=-O2 --test
```

```powershell
python -I .\sdk\bootstrap.py --sdk .\sdk-win --out .\rebuilt -j 4 --opt=-O2 --test
```

The program validates the list and digests in `lib/cxc-bootstrap/inputs.json`. The seed builds the driver, the second entry point, and the native cppgm code. The first rebuilt hosted executable compiles all those sources again with an empty object directory. Both builds link a hosted compiler and a native-only compiler. They reuse the installed GNU driver objects, compiler passes, target runtime and host link tools. The runner also compiles a pattern-matching program and requests native LowIR from each driver.

Inspect `bootstrap.json` for each producer digest, object record and final compiler digest. A mismatch is an error. `--test` runs the compiler suite using the second hosted executable and writes `tests.json`. The generated SDKs carry fresh `share/cxc/sdk.json` records. These are unstripped binaries, so their digests can differ from the distributed seed.

## Rebuilding the GNU passes as well

The full Linux bootstrap uses CXC as the host C++ compiler and the seed GCC as the host C compiler. Each generation rebuilds the GNU C and C++ compilers, LTO, runtime libraries, the patched standard library, both CXC drivers and the native engine. The source archive is verified before use. The new compiler builds the second generation from the same patched sources with a new object directory.

```sh
python3 -I sdk/bootstrap_full.py --sdk /var/tmp/cxc-17/linux/stage/opt/cxc \
  --work /var/tmp/cxc-full --archive /var/tmp/cxc-17/distfiles/gcc-17-20261213.tar.xz \
  -j 6 --test
```

Use `--resume` with the same paths to continue an interrupted build. The work root must be outside this repository. Both generations deliberately use the same configure location in succession because GNU embeds the configuration command. Each finished build, including objects and the staged SDK, moves to `generation-1` or `generation-2`. No objects from the first build enter the second.

The report `bootstrap-full.json` names the host tools and libraries outside this comparison. Its `artifacts` maps cover the compilers, passes, selected tools, startup objects and selected libraries. Compare these files by SHA-256. The script keeps all differences, exits with a failure on a mismatch, and runs the requested tests even if artifacts differ. It does not assert byte equality for every installed file or archive. The Windows cross-build has its own [input manifest](windows-sources.json). Run the hosted bootstrap on a Windows machine to test that build.
