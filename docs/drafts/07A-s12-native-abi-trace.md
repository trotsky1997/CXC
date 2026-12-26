# S12 Native x86-64 SysV call ABI and Itanium physical symbols (draft)

Scope: current ordinary Linux x86-64 calling convention and typed symbol identity. Not new linkage, architecture, exception or runtime interfaces; separate staged Strict same-TU proof is not replaced by external interoperation.

Independent direct unit calls the genuine production `classify_call` planner from the source-built native objects. Seven exact typed cases observe register identities (RDI...R9, XMM0...XMM7), stack offsets and whole-object widths, independent GP and SSE exhaustion, mixed SSE/integer eightbyte argument and result register identity, rollback of a mixed object when GP registers are exhausted, hidden destination pointer consuming RDI for a 24-byte result, and an actual 128-byte memory argument. Three controlled typed boundary tests reject an individually oversized object, cumulative unrepresentable stack argument area and excessive alignment. The planner units allocate no large objects and execute no malformed binary.

The real CXC primary translation unit and an independently authored ABI partner share typed source declarations only. They test both caller/callee directions, six+two integer arguments, eight+one FP arguments, combined seven GP/nine SSE inputs, mixed two-eightbyte, two-GP, two-SSE returns, memory-class three-eightbyte return, whole-aggregate argument spill with trailing FP in XMM, and ordinary C++ overload plus const member symbols. Values are chosen as exactly representable integer/half-quarter binary fractions; every position has an independent weighted witness. The primary also performs 128 actual by-value calls with a 128-byte `Large` in one source function, verifying actual memory arguments and return values; no synthetic baseline.

Compile both sides with the actual Native CXC first, link with the existing internal linker and run (exit 42). Separately compile only the same partner's independent ordinary test source with the explicitly authorized reference GNU C++ compiler. Link that reference partner object with the *unchanged Native primary object* using the actual internal linker; execute the same tests again (exit 42). Reference compiler and assembler execution is explicitly isolated and identified in the process audit, never in the Native commands. No external compiler as product fallback. Physical ELF symbol table and relocation records show the actual C and known Itanium typed overload/const member names, defined on one side, undefined and referenced on the other; the runtime witness verifies actual parameter and return interoperability. Reject wrong typed-layout static assertion and incompatible C-linkage declarations before producing/replacing output, without ever executing a mismatched call.

Actual producer counters include cache requests/hits/misses, boundary layout builds (including entry/scratch), GP/XMM/stack parts and stack bytes, sret/result parts, actual memory-class eightbyte visits, function symbol requests/hits/misses and actual mangling substitution and output work. Measured monotonic time records the genuine Native and isolated reference invocations. Root causes of redundant actual work can justify a narrow improvement on the current ABI contract only, preserving exact real source, symbols and calling conventions and re-running the same workload. No speculative optimization, no extra unrelated baseline.

```sh
python3 dev/tests/native_s12_abi_trace_cli.py --compiler /path/to/cxc --abi-unit /path/to/call-abi-trace-unit --reference-cxx "$(command -v g++)" --strace "$(command -v strace)" --audit-log /tmp/s12-exec.log
```

The Native compiler, real planner unit, actual internally linked test executables, and separately requested genuine reference GCC partner each have their own audited invocation. Cloud ptrace prohibitions require explicit `--without-process-audit`, which does not establish process purity.

Primary references: [x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI) §3.2.3 (parameter passing), [Itanium external names](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#mangling) §5.1, [ELF symbol table](https://gabi.xinuos.com/v42/elf/05-symtab.html). CXC PA9, PA25/27/28 existing typed contracts are the current target scope, not generic complete ABI compatibility.

Observed exact-stage results: pending unique shared Native compiler/artifacts.

