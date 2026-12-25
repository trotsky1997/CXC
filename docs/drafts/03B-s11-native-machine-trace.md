# S11 Native x86-64 instruction/ELF object evidence (draft)

Scope: currently supported Linux x86-64 Native machine selection/encoding and relocatable ELF serialization and reader. No new ABI, multi-input linker, runtime, Windows or other target claim; the already existing internal linker is used only as a genuine execution/reader oracle.

The independent ordinary Native workload emits 128 distinct non-inline unsigned scalar functions, a shared state-updating leaf, a long forward conditional covering 128 real calls, a bounded loop back edge and a checked entry point (132 defined functions). The actual generated executable checks both arms of each written function, both values of the long conditional, loop result and global store side effect, returning exactly 42. It uses the declared nonthrowing/no-RTTI subset on the actual native target, not an external compiler.

Instrumentation records selected LowIR/MIR nodes, retained function counts, physical machine encoding visits/encode passes, actual branch relaxation sweeps/checks/prefix and offset lookup work, declared short and long branches/fixups, code bytes/serialized sections and relocation count, and actual front/lowering/select/encode phase timing. The ELF64 observer uses the real object data to count its physical sections, symbol/function ranges and relocation records (including actual section and symbol indices and the sizes of common relocation fields); it distinguishes initialized .data from zero-fill .bss. GNU objdump independently decodes actual instruction boundaries and near/short branch and call encodings; no raw byte search or fabricated code. The test's real Native reader uses the same production decoder linked from the exact current object files and receives this generated object. It accepts the actual serialized model and rejects seven controlled, bounded structural corruptions of in-memory copies (truncated header, invalid section table/length, symbol and symbol-table index, relocation symbol and offset). No invalid image is executed. The normal public internal-link entry also refuses a private malformed table while preserving prior output; the valid object is linked and executed as the separate oracle.

The initial workload measures actual physical work before any scoped optimization. Any real repeated machine relaxation/encoding inefficiency must motivate a narrowly targeted current-stage improvement preserving emitted instruction and runtime semantics, same representative source and true resource gates; retain actual initial/after receipts, never invent a wall-clock baseline. Monotonic elapsed records necessary invocations only. No unrelated benchmarking.

```sh
python3 dev/tests/native_s11_machine_trace_cli.py --compiler /path/to/cxc --reader-unit /path/to/elf-reader-trace-unit --objdump "$(command -v objdump)" --strace "$(command -v strace)" --audit-log /tmp/s11-exec.log
```

Audit accepts only the exact requested tool per invocation (actual CXC, actual reader unit, independent objdump, and the genuinely internally linked test executable), not an external front end. On a ptrace-prohibited environment choose `--without-process-audit`. Source unit and Python runner are checked in; actual reader objects linked without a fake parser.

Primary references: [ELF sections and indices](https://gabi.xinuos.com/v42/elf/03-sheader.html), [ELF symbols](https://gabi.xinuos.com/v42/elf/05-symtab.html), [x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI), [GNU objdump](https://sourceware.org/binutils/docs/binutils/objdump.html), and CXC PA24/29 contracts. The primary ABI/documentation references are background for actual serialized structure, not a claim of complete future ABI compatibility.

Observed exact-stage results: pending shared build and actual unit link.

