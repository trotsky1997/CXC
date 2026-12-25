# Stage 02 — structural C++ syntax and AST

The PA5 source grammar and original 341 fixtures establish the scope; original inputs, expected statuses and AST references remain unchanged. The current public compiler syntax-only command is `cxc emit ast --backend=native -std=c++23 source.cpp -o tree.ast`. The historical internal course runner `cppgm` retains its own unchanged assignment protocol solely for running PA5 fixtures. This does not restore a removed public CXC CLI alias.

- Function declarators retain ordered cv qualifiers, ref qualifier, exception specification, trailing return, virtual specifiers and trailing requires-clause. Repeated/backwards qualifier slots fail during syntax parsing. See direct Parser unit and real `native_ast_declarator_grammar_cli.py`.
- Statement/expression syntax retains structured nodes, edition-specific alias-initializers, case/noexcept conditional grammar, positive/negative consteval-if compounds and empty/multiple C++23 subscript argument list. The independent Parser and CLI fixtures verify exact locations, not later overload behavior.
- Written global, named and private module fragments, named imports/reexports, partition names, attributes and ordinary/explicit export declarations have a borrowed structured AST view. The ordinary compiler path still rejects unavailable module semantics; the scanner retains its own S01 route. The public AST driver prints the module document within real per-TU delimiters, keeping its SyntaxUnit alive.

Production test entry points: `native_ast_declarator_grammar_{unit.cpp,cli.py}`, `native_statement_expression_structure_{unit.cpp,cli.py}`, `native_module_fragment_ast_{unit.cpp,cli.py}`, and original PA5. Build ordinary CXC and the course program using the same current stage source and native objects. No type system, overload engine, interpreter, BMI, or later-stage code generator modifications are included.

References: [dcl.fct](https://eel.is/c++draft/dcl.fct), [stmt.pre](https://eel.is/c++draft/stmt.pre), [stmt.if](https://eel.is/c++draft/stmt.if), [expr.sub](https://eel.is/c++draft/expr.sub), [module.unit](https://eel.is/c++draft/module.unit), [module.interface](https://eel.is/c++draft/module.interface).

The separate AST-only regression dev/tests/native_s02_existing_syntax_cli.py preserves explicit object parameter syntax and multidimensional/pack/comma subscript syntax, including old-edition and invalid forms. Existing semantic tests remain untouched.

All translation units are parsed before opening the requested AST output. The CLI test checks that an existing complete AST is not truncated by a later invalid input and that an absent path remains absent after a failed two-TU parse. The new statement fixture also requires no newly published artifact after rejection. This is a parsing publication boundary, not a promise of atomic I/O failure handling.

## Exact source-only release receipt

Build from the prior published S01 branch plus only this stage's production diff. The actual links used:

```sh
build="$PWD/build/s02"
mkdir -p "$build"
make -C dev -j2 cxc cppgm CXX=g++ CPPGM_HOST_CXX=g++ \
  CC_FLAGS='-std=gnu++23 -Wall -O0 -fno-strict-aliasing' OBJ="$build/obj" CXC_OUTPUT="$build/cxc"
CPPGM_TEST_JOBS=2 make -C pa5 test CPPGM_SKIP_DEV_REBUILD=1
for t in native_ast_declarator_grammar native_statement_expression_structure native_module_fragment_ast native_s02_existing_syntax; do
  python3 "dev/tests/${t}_cli.py" --compiler "$build/cxc" || exit 1
done
python3 dev/tests/native_p1689_scan_cli.py --compiler "$build/cxc"
```

Observed: original PA5 **341/341**. All four direct parser/AST production units passed (the preceding declaration-intent unit included). All four public AST groups passed: qualifier sequence plus nine malformed inputs and failed two-TU output preservation; alias/consteval/case/noexcept grammar, subscript structure and thirteen physical-token diagnostic negatives; written module fragments/attribute/import/namespace/body syntax and normal compile gate; original explicit-object/multi-subscript syntax five positive and six negative controls. The nested inline namespace default mode emits its extension diagnostic, while explicit strict C++17 rejects it. The S01 source scanner regression passed six native/GNU request pairs. An initial original PA5 invalid for-init alias was incorrectly accepted, and an initial AST output test exposed a published header despite parse rejection. Both were corrected and re-run. No original PA5 input or reference was edited. A false initial AST token-label expectation was corrected to match the structured printer's actual label, without relaxing its order/negative tests.

The joint CX side has passed its scoped container/range/matrix source-only checks and installed consumers, as confirmed by its release owner. This satisfies S02 only. It does not accept later lookup/type, template/constraints, constexpr, semantic module loading, or general output optimizations.
