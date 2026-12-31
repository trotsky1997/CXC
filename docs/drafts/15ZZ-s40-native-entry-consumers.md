# S40 G1 Linux x64 entry dependencies

The two current Native driver objects import parse_target, module BMI
reading, SDK discovery, semantic analysis, LowIR program construction
and program lowering. Compile the real providers, compare exact strong
definitions with the imported names and exercise the independently
linkable consumers. The completed-definition ordering check compares
lengths before comparing the entire live range of symbol IDs. An unequal
sequence still requires a stream reorder. The selected SDK need not expose
an unrestricted equality operation for arbitrary integer vectors.

## Reproduction

With a matched Linux x86-64 SDK, choose a new directory for each check.
Run the following from the CXC checkout.

```sh
work=$(mktemp -d)
for check in entry_consumers module_manifest; do
    python3 -B "dev/tests/native_s40_${check}_cli.py" --compiler "$SDK/bin/cxc" --directory "$work/$check"
done
```

The third candidate from the December 31 maintenance build used C++29,
ordinary Native, Linux x64, CPU and installed target headers. The two
original sources include four and three repository runtime headers
directly. The harness enumerates these seven source dependencies
separately and requires actual installed headers for the other SDK inputs.
The entry objects were 887,304 and 1,059,480 bytes. Fifteen production
objects supplied 42 distinct imported global functions. Each must match
a complete physical name in both the import and definition tables.

| Provider | Imported functions |
| --- | ---: |
| driver/source_options | 14 |
| sema/analyzer | 5 |
| driver/host_environment, lower/program_lowering | 4 each |
| opt/optimizer | 3 |
| lowir/program, lowir/validator | 2 each |
| native/target, driver/native_module_bmi, driver/native_sdk_discovery | 1 each |
| syntax/ast_printer, support/memory/arena, gpu_compile/stages | 1 each |
| sema/class_templates, sema/semantic_dump | 1 each |

Source language and option decoding now has its own production unit in
both the frontend makefile and libcxc package. It uses the same dialect
table and preprocessor option types as the driver. Tests cover C, C++,
unsupported combinations, exceptions, warning precedence, embed paths,
SSE levels, device selection, debug modifiers and contraction policy.
The class instantiation search walks the live stack from newest to oldest
and reacquires the frame after linking patterns. Scope dumping, pack
binding and control-flow edge insertion construct the selected pair
directly. The wide integer printer appends the exact digit count.

Four programs linked by cxclinker returned 42. The target matrix checks
canonical names, aliases, invalid spellings and a counted NUL. The BMI
test checks all truncations, trailing bytes, flags, duplicates, limits
and byte-identical re-encoding across editions 20, 23, 26 and 29.
The options program exercises the extracted functions. The Strict report
program emits a rejected report through a real output transaction and
checks invalid destinations and an unsealed ownership result. Its 18,198
bytes matched the hosted production writer, including control escapes
and a 64-bit line number. The selected writer stops at a failed byte
write, preserving the field order and the prior acceptance checks.

## Strict module program input

The real manifest reader consumes at most 256 KiB plus one lookahead byte
through a checked binary FILE owner. A complete read requires EOF, no
stream error and successful close. Physical aliases compare device then
inode. The graph's result vector doubles as its FIFO queue. Each provider
is appended once, when its last preceding dependency is satisfied.
The Native program linked the BMI provider and passed 25 cases, including
two manifest versions, parent and leaf aliases, reserved names, exact and
excess byte and unit limits, simultaneous ready providers, cycles, grouped
packages and unchanged state on rejection. Three hosted units also passed
eight checks each.

The complete toolchain still requires the link-output transaction. The
selected platform contract cannot create a backup hard link or restore
an existing inode through the general rename operation. The original
transaction remains required. Full driver linking, Strict source approval
and self-bootstrap remain open.
