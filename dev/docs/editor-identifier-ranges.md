# Native editor identifier locations

The native `--emit-editor-facts` path emits a physical byte range only for a
parser name token whose written bytes remain available in the translation
unit's source manager. The existing `file`, `line`, and `column` fields remain
presumed point locations; columns are one-based byte columns.

A directly written identifier observation adds:

```json
{"extent":"byte-range","range":{"file":"input.cpp","beginByte":4,"endByte":9}}
```

`beginByte` and exclusive `endByte` are offsets in the indicated input image,
including any UTF-8 BOM and CRLF bytes. The token range is independent of the
translation unit's opaque location number and its inclusion's base. Original
primary input streams are retained just like files; built-in declaration text
does not establish written source provenance. Included files use their actual
inclusion path and image, rather than an offset in the including file.

Simple declarators, function declarators, aliases, identifier expressions, and
member identifier expressions use the parser's actual name-token location.
Qualified names expose the final identifier, not the entire qualification or
expression. Other expression/declaration observations stay point-only.

Macro expansion and substituted arguments retain a provenance flag across
rescanning, including a self-replacing macro whose spelling happens to equal
its invocation. These tokens do not get ranges. A spelling produced by line
splicing or a universal-character name also stays point-only. Once an
inclusion has entered a `#line` mapping, even a subsequent reset does not prove
an original-file byte range. Such observations have `"extent":"point"` and no
`range`; this applies to transformed CPP2 material with presumed CPP2 source
locations. This feature does not claim a complete CPP2 transformation map or
whole-expression source spans.

`SourcePositions::written_identifier_range` defaults to false for producers
without source provenance. `Preprocessor` supplies the real implementation;
`sema::editor_identifier_location` consumes it without reopening source files.
The existing caller-supplied source-bound API remains available to producers
that already own a proven physical identifier image.

Source units are `tests/editor_identifier_range_unit.cpp` (registered with
`cxc-editor-shadow-unit-build`) and the identifier cases in
`tests/editor_scope_batch_cli.py`. This delivery only writes source and test
source; no build or test execution was performed.
