# Stage 01 — CXC compiler inputs and source dependency discovery

This is the compiler half of the stage. It does not release CX Core or claim an ISO-conforming compiler. The four course executables use their unmodified PA1–4 test inputs, expected text and expected exit statuses. The normal public CXC frontend is separately exercised with source files; passing a course test is not a substitute for its behavior.

| Original responsibility | Independent exercises through real entries |
|---|---|
| PA1: physical input, source translation and pp tokens | Original `pa1` tests; `dev/tests/native_translation_phase_unit.cpp` and `native_translation_phase_cli.py`: tool and normal compiler handling of malformed UTF-8, dialect-specific trigraphs, CRLF/logical line splices, and raw-string preservation. Standalone course default and explicitly selected ISO editions are distinct input contracts. |
| PA2: numbers, characters, strings, typed tokens | Original `pa2` tests; `pa2_numeric_literal_unit.cpp` and `pa2_numeric_literal_cli.py`: four integer bases, suffix/range/rounding, actual compilation and linked execution. `fixtures/numeric-utf-code-units/unit.cpp` and `native_numeric_utf_code_units_cli.py`: numeric UTF or wide code units are not interpreted as Unicode scalar names. Five bad scalar/width cases reject without emitting an object. |
| PA3: controlling expressions | Original `pa3` tests; `fixtures/pp_integer_representation/unit.cpp` and `native_pp_integer_representation_cli.py` check target signedness, short-circuiting, overflow diagnostics and a real program returning 42 at the observed boundary. |
| PA4: macros, directives and search | Original `pa4` tests; `native_dependency_exists_probe_{unit.cpp,cli.py}`, `native_include_physical_search_{unit.cpp,cli.py}`, `native_macro_header_spelling_{unit.cpp,cli.py}`: quote versus angle search, #line diagnostic name versus physical origin, macro-selected spelling, successful existence-only probes and actual Make dependencies and ELF execution. |
| Source dependency scanner | `native_p1689_rule_unit.cpp`, `native_p1689_scan_cli.py` and the module attributes/imported-types units and CLI tests: one translation unit per scan, physical dependencies, real JSON provider/requirements, prefix/private-fragment metadata, and compilation with the actual GNU consumer. Not an implementation of native BMI loading, or a CX cache/build invalidation engine. |

## Reproduce

Build `cxc pptoken posttoken ppexpr preproc` in `dev/` from the milestone sources. With the tools built, run `make -C pa1 test CPPGM_SKIP_DEV_REBUILD=1` and repeat for pa2, pa3 and pa4. This does not regenerate references. The CXC public scanner uses the existing normal driver:

```sh
cxc --backend=native -std=c++23 -E -MD -MF unit.d -fdeps-format=p1689r5 \
  -fdeps-file=unit.ddi -fdeps-target=unit.o module.cpp -o unit.ii
```

The scan's parser mode recognizes named-module boundaries from preprocessed tokens. It does not require a BMI to scan a translation unit whose types are supplied by an import. The stage-only source patch selects just this mode, the CXC toolchain's forwarding/output code and JSON writer, preprocessor/lexical changes, fixtures and stage documentation. The milestone already has a public native/GNU backend selector and routes the GCC spelling above. No new general-purpose driver, interpreter migration, template/deduction semantics, or multidimensional subscript work is necessary. The Hosted numeric comparison uses a real configured CXC/GNU toolchain; the patch includes no redistributed GNU binary. Input/output collisions are rejected without modifying source or included headers. Missing-header creation monitoring, full build graph invalidation, PCH/BMI reuse and native BMI code generation are not claimed.

References: [working draft lexical conventions](https://eel.is/c++draft/lex), [character literals](https://eel.is/c++draft/lex.ccon), [conditional inclusion](https://eel.is/c++draft/cpp.cond), [GNU include search](https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html), [P1689R5](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p1689r5.html).

For example, from the root of the patched tree on Linux x86-64:
```sh
build="$PWD/build/s01"
mkdir -p "$build"
make -C dev -j2 cxc pptoken posttoken ppexpr preproc CXX=g++ CPPGM_HOST_CXX=g++ \
  CC_FLAGS='-std=gnu++23 -Wall -O0 -fno-strict-aliasing' OBJ="$build/obj" CXC_OUTPUT="$build/cxc"
for suite in pa1 pa2 pa3 pa4; do
  CPPGM_TEST_JOBS=2 make -C "$suite" test CPPGM_SKIP_DEV_REBUILD=1 || exit 1
done
python3 dev/tests/native_translation_phase_cli.py --compiler "$build/cxc" \
  --pptoken dev/pptoken --posttoken dev/posttoken --ppexpr dev/ppexpr --preproc dev/preproc
python3 dev/tests/native_numeric_utf_code_units_cli.py --compiler "$build/cxc" --elf-host-linker /usr/bin/g++
python3 dev/tests/native_pp_integer_representation_cli.py --compiler "$build/cxc" --elf-host-linker /usr/bin/g++
for fixture in native_dependency_exists_probe native_include_physical_search native_macro_header_spelling \
               native_p1689_scan native_p1689_imported_types native_p1689_attributes; do
  python3 "dev/tests/${fixture}_cli.py" --compiler "$build/cxc" || exit 1
done
python3 tests/luna_b2_03a_lexer_driver_examples.py --compiler "$build/cxc"
# HOSTED_CXC and SDK_EXEC are the actual, separately configured Hosted compiler and its
# execution-environment launcher (not a replacement for the native result).
python3 dev/tests/pa2_numeric_literal_cli.py --compiler "$build/cxc" --elf-host-linker /usr/bin/g++ \
  --hosted-compiler "$HOSTED_CXC" --executor "$SDK_EXEC"
```

## Observed release-source result

The compiler-specific stage patch was applied to a separate export of the original milestone branch. The four course programs and ordinary CXC were linked against those sources, reusing objects only for unchanged source/header dependencies under the same compiler and flags. The official PA1, PA2, PA3 and PA4 targets passed 67/67, 42/42, 21/21 and 125/125. Six direct production units passed. Eleven real CLI fixtures passed: translation across five entries, Unicode/wide numeric units, controlling-expression arithmetic, existence probes, physical header search, macro header spelling, six native/GNU P1689 pairs, scanning before BMI followed by a real three-TU GNU link/run, module attributes, the original normal lexer/driver fixture, and the numeric dialect fixture. Its native C++23 and reference Hosted experimental C++29 paths produced two actual executables; the Hosted reference is not included as a stage binary.

An earlier combined run exposed a real regression in the historical PA1 default on CRLF, even though the modern translation fixture alone had passed. The explicit modern edition path and the assignment default are now tested against their distinct source contracts and all original reference files were left intact. Another joined test identified wide numeric code-unit bounds in the PA2/PA3 path; after correction the user program ran with result 42 and all six invalid expressions were diagnosed. These observations close only CXC's stage-01 frontend/scanner contract, not the overarching joint stage or subsequent semantics, code generation, SDK, or release work.

The CX stage-specific source also passed its eight CTests, actual Hosted seven-translation-unit installation, external header/module execution and six native/Hosted scalar runs. The owner of the joint release confirmed the combined S01 gate; S02 and later stages are not included.
