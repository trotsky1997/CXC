# S40 Linux x86-64 selected runtime regressions

## Exception state in the installed SDK

The [CP24 evidence](04A-s40-native-selected-eh-tls-archives.md) measured 294 references to the exception-handler TLS slot in the selected stdexcept object. The old test still required that historical count. The production validator already requires 390. [CP29 and CP77](13A-s40-native-self-bootstrap.md) added `out_of_range` and `overflow_error` respectively. Both are generated in the existing `sdk/runtime/native_stdexcept.cpp` translation unit.

The current test joins each `R_X86_64_TPOFF32` relocation to the target section by ELF section index and to the exact function by code range. Several sections have the same name. The following counts come from the current single-member stdexcept archive.

| Owner | TLS references |
|---|---:|
| Two `message_owner` copy constructors | 12 |
| `logic_error` | 90 |
| `runtime_error` | 90 |
| `length_error` | 48 |
| `invalid_argument` | 48 |
| `out_of_range` | 48 |
| `overflow_error` | 48 |
| Grouped `bad_alloc` constructor aliases | 6 |
| Total | 390 |

The ungrouped text contains 384 references. Each added derived type contributes four constructor variants at six sites each, two destructor variants at six sites each, and one deleting destructor at twelve sites. The two aliases in the grouped text share the same six sites. Functional and memory archives still require 30 and 66 references, respectively.

The test checks the exact undefined global TLS symbol, relocation kind and addend, target code section, instruction bytes, distinct offsets and section totals. It damages only private copies. Both an extra relocation and a missing one must reach the stdexcept TLS section-count diagnostic. The other six controls exercise the reserved symbol name, symbol type, addend, instruction, relocation kind and relocation target. Inspection without the optional components must read none of those three archives. After restoration the selected inspection must succeed and the originals must match their initial bytes.

```sh
python3 -B dev/tests/native_s40_selected_eh_tls_archive_cli.py \
  --compiler "$SDK/bin/cxc" --install-receipt "$INSTALL_JSON" \
  --directory "$RESULTS/eh-tls" --strace /usr/bin/strace
```

Use the matching freestanding-runtime installation receipt and a fresh result directory. The test uses an isolated sibling directory for temporary SDK copies. On the 6w N2 replay a private installation was compared byte for byte with the generation's installed SDK before executing the controls. Default inspection and restored inspection returned 0. All eight selected malformed inputs returned 2.

## Checked map access

Both selected maps implement exact-key `at`. The historical direct-mode negative input compiled successfully when it looked up a missing key. A missing key is a runtime error. The ordered and unordered tests now exercise mutable and const lookups, check that accessing a missing key throws `std::out_of_range` without inserting, and verify that a successful mutable lookup refers to the stored mapped value. The separate negative input attempts assignment through the const result and must produce a semantic diagnostic at that input.

A second invocation isolates the checked access cases from the original allocation and rollback measurements. The original ownership checks continue to require exactly 119 balanced maps and releases for the ordered tree, and 111 for the hash containers. Direct mode also exercises rejected interfaces and the existing Strict refusal. The installed mode uses only the selected SDK headers.

```sh
for test in map unordered; do
  script="dev/tests/native_s40_selected_${test}_cli.py"
  python3 -B "$script" --compiler "$SDK/bin/cxc" --directory "$RESULTS/$test-installed" --installed
  python3 -B "$script" --compiler "$SDK/bin/cxc" --directory "$RESULTS/$test-direct"
done
```

Use Linux x86-64 with syscall tracing for the allocation checks. The 6w runs used the original x86-64 compiler and SDK under full-system emulation with the SDK mounted read-only.
