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

## Actual exact-stage S11 results

The unique source-built candidate compiled the generated ordinary x86-64 source, inspected its genuine ELF, independently disassembled it, accepted the production reader unit including all seven malformed-buffer assertions, linked the valid object internally, ran its real executable with exit 42, and rejected the malformed public-reader input without replacing the previous output. All six actual invocations passed (the reader unit includes one valid decode and seven required local buffer refusals). The unit was compiled once in its own path against the exact shared production ELF-reader and ObjectFile objects; no other production object was rebuilt by this lane.

Actual compiler counters:

| Measurement | Actual value |
|---|---:|
| Selected and retained function definitions | 132 / 132 |
| LowIR / MIR instructions | 1,951 / 2,228 |
| Physical encode passes / MIR visits | 263 / 4,452 |
| Branch relaxation sweeps / checks | 133 / 649 |
| Relaxation offset queries / prefix steps | 1,212 / 1,039 |
| Short / long local branches | 145 / 245 |
| Actual code fixups | 647 |
| Encoded function code bytes | 9,736 |
| Producer section/symbol/relocation counts | 4 / 135 / 779 |
| Producer section byte count / peak RSS | 13,916 bytes / 15,612 KiB |

Genuine ELF64 relocatable object: 37,856 bytes on disk, 11 serialized sections including structural tables, 136 symbol entries including the null entry, 132 defined functions including all 128 probe functions, 10,656 physical .text bytes including padding, 779 relocations (135 PC32, 644 PLT32). Actual .text relocation targets included 385 leaf references, one bias and two sink references. The same source-built decoder accepted the six reader-model sections, 136 symbols, 132 functions, 10,656 text bytes and 647 **loaded** relocations (the reader intentionally drops unwind/non-loaded relocation sections). The standalone structural counts need not equal all serialized ELF administrative tables.

Independent GNU objdump decoded 145 rel8 branches, 501 rel32 branches (includes external near tail jumps as well as the local long branches), 388 direct calls and ten return instructions. Counts are from real disassembled instructions, not arbitrary byte-pattern matches. Valid internal link and genuine machine execution returned 42 after checking all written probe arms, full long branch, loop and global side effects.

Seven direct reader rejections: truncated header, malformed section table, section contents outside file, symbol section index outside table, bad symbol table link, relocation symbol index outside table and relocation offset outside section. Actual public input error `invalid.o: malformed section header table` preserved prior user output. Invalid in-memory objects and the invalid input file were never executed.

Actual monotonic timings: compile 76.320607 ms, independent disassembly 6.296649 ms, direct reader unit (valid plus seven rejected) 2.720421 ms, native internal link 3.358977 ms, actual executable 0.789421 ms, public malformed reader rejection 3.690304 ms. The compiler's actual phase clocks (milliseconds) are front 14.6077, lower/object 56.4042, select 11.4337, encode 2.11718. 

This measured workload exhibits bounded two-pass encoding (263 across 132 retained definitions), 133 actual relaxation sweeps and no evidence of excessive pathological repeated branch/reader work. No speculative optimization was introduced or invented elapsed speedup claimed. Cloud process auditing was explicitly not observed; independent actual WSL audit remains a separate gate. The ordinary runtime and reader tests do not substitute for the separate Strict final machine validation gate.

