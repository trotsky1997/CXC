# S40 G6 additional Linux x86-64 CPU compiler tests

The bootstrap process runs the Cpp2 scalar regression against each newly installed compiler. The extra product suite uses the installed N2 named by a successful ordinary S40 two-generation receipt. It runs ten existing CLI programs with no SDK header replacement. The test controller and the independent reference compiler run outside the selected compiler's dependency closure.

| CLI suffix under `dev/tests/native_s40_` | Exercised behavior | Linked test images |
| --- | --- | ---: |
| `constructor_shared_returns` | Shared and separate returns, member destruction, throwing destructors and filesystem paths | 4 |
| `nested_initializer_lists` | Two CX reductions, partial construction, nested lists and exception traces against GCC | 12 |
| `cx_modules` | Actual `cx.core` provider, exported names and BMI, original consumer and error-report implementation | 1 |
| `product_containers` | Installed containers, derived ownership and CX's ordered JSON consumer, invalid array index and throwing move controls | 2 |
| `assignment_order` | C++11 through C++23 assignment sequencing, reference results and cleanup on exceptions | 9 |
| `mapping_emplace` | Variadic mapped construction, explicit keys, duplicate handling and rollback | 2 |
| `string_floating` | 11,298 reference values per edition and include order, fixed and shortest output, unsupported overload | 9 |
| `type_reflection` | CX's type-reflection catalog input and additional supported and rejected operands | 4 |
| `function_contracts` | Enforced predicates, virtual order, return handling, expected violations, and invalid declarations | 14 |
| `pattern_matching` | C++29 integral patterns, constant expressions, nested control flow, exceptions and invalid arms | 2 |

The selected 59 images target recent compiler and runtime changes used by CX. The ordinary module test covers the core provider and its consumer. The full CX provider graph, actual scheduler behavior and incremental work belong to the separate X1 build and self-use jobs. This selection excludes historical fixed-SDK checkpoints, future stages, other operating systems, GPU targets and Strict. It does not represent a run of every test in the repository.

## Reproduction

Run from CXC with the actual bootstrap output, a corresponding CX checkout and a fresh result directory.

```sh
python3 dev/tests/native_s40_n2_products_cli.py \
    --receipt "$BOOT/receipt.json" --cx-root "$CX" \
    --directory "$WORK/n2-products" --host-cxx g++
```

The reference compiler must produce locally runnable C++23 executables. The optional `--runner` launches only the selected Linux compiler and its test programs. It must preserve paths, arguments, working directory, child output and signal status. The contract tests exercise deliberate failures in child processes.

`products.json` identifies both generation products, each test script, its arguments, elapsed time, status and output paths, and the individual tool invocations, inputs, diagnostics, linked executables and link facts. Keep the original workspaces for replay. The joint checker can call `verify_products(report, cxc_path)` after authenticating both bootstrap receipts. A standalone product suite does not certify the whole milestone.
