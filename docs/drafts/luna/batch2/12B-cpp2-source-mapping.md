# 12B: Cpp2 physical source-map offsets

This draft records the compile-only Cpp2 mapping contract owned by lane 12B.
The built-in translator writes `<generated physical line>\t<Cpp2 physical
line>` rows to the generated `.cxmap` file. Rows are one-based, sorted by
generated line, and the first non-whitespace source-located text on a
generated line wins. Synthetic support text is intentionally unmapped.

The fixture uses one declaration whose generated declaration and definition
both point to Cpp2 line 3, then uses an undefined identifier on Cpp2 line 6.
It observes the generated line, the map row, and the native compiler's
generated-file diagnostic line. A second source contains `#line 900`; its
mapped answer remains physical Cpp2 line 2. A rejected translation is required
to leave neither a generated file nor a `.cxmap` pair.

Positive controls are the successful translation, repeated line-3 mapping,
unmapped synthetic include, and the line-2 mapping despite `#line`. Negative
controls are the undefined identifier (native `-fsyntax-only` must fail) and
invalid namespace-requires input (translation must fail and leave no pair).
These controls observe physical line offsets and diagnostic provenance only;
they do not claim automatic CXC remapping, columns, UTF-16 ranges, ABI,
linking, Strict behavior, or runtime behavior.

The corresponding source-ready test is
`tests/luna_b2_12b_cpp2_source_mapping.py`. It has not been run here. The
pending command, requiring the real translator and native CXC executable, is:

```sh
python3 tests/luna_b2_12b_cpp2_source_mapping.py \
  --cppfront <real-cppfront> --compiler <real-cxc> \
  --include sdk/frontends/cpp2/include \
  --runtime-include sdk/runtime/include \
  --directory /tmp/cpp2-12b-source-map
```

No executable or runtime result is implied until that command is run.


## Actual scoped cloud acceptance

Actual unchanged fixture exit0 with genuine packaged SDK cppfront and genuine native CXC using checked-out sdk/frontend/runtime headers. Positive translation emitted generated C++ and actual .cxmap; repeated function anchors and synthetic support exclusion asserted; missing_value native compile-only exit1 at generated line15 mapped to original line6. Physical #line directive control output/map pass, invalid namespace requires translation exit1 with no generated/map artifacts. No target executable run, no broader Cpp2/full Strict/hosted driver claim. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
