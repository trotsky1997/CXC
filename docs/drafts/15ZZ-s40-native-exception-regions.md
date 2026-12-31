# S40 ordinary Native exception regions

Two CX failures reduced to three independent errors in the Linux x86-64 CPU lowering. These tests use real selected Native objects and cxclinker. The reference compiler builds only a separate executable for comparison.

## Nested initializer lists

A conditional expression inside an initializer-list element can branch while that element owns the top exception record. Ending the full-expression segment at the branch popped the element's record instead. The explicit region now closes at its own join. The reduced `Plan::data()` example in `lean.cpp` crashed on SDK 6t. A build with just the branch fix ran both paths to completion but returned 11 in `partial.cpp`, leaving one live element after a throwing argument.

Conditional class temporaries introduce a second problem. All paths in a tracked full-expression share a cleanup chain. During array construction the number of completed elements belongs below the temporaries made by those elements. Dropping that record on completion before building the shared chain lost the exception path for a partially initialized array. The counter now starts at zero even on paths that skip the array. It counts completed elements while the array is being built, then returns to zero when the completed array acquires its own lifetime. The partial record stays in order until the exceptional chain is built. It is then removed before normal destruction.

`native_s40_nested_initializer_lists_cli.py` runs the original reductions, both orders of the conditional and scalar elements, and a differential trace. For each branch and shape, a normal run identifies all throw sites. The next runs throw at each site in turn. The trace records construction, element identity at destruction, local catch and rethrow, and the final live count. The examples cover one to four nested lists, eight and nine elements, skipped branches, extended lifetimes, temporaries shared with a conditional, short-circuiting, and exceptions from destructors on normal exits.

## Constructor returns

A constructor can share a return continuation when more than one return leaves the same automatic objects alive. This path bypasses the ordinary return lowering. The constructor's last subobject cleanup must stay active until after the local destructors finish and must end before control returns to the caller.

`native_s40_constructor_shared_returns_cli.py` checks the shared terminal, an independent early exit, a constructor with no cleanup for members, two returns in a local try block, rethrow, an exception from a local destructor and a later exception in the caller. It tests the path-building pattern of CX's `NativeIncrementalCache` with the selected `std::filesystem::path`. It also inspects the header-free example's LowIR. The old shared terminal returned without an `eh_end` and fails this check even if a particular optimized executable happens to succeed.

## Reproduction

Use fresh directories, a matching selected Linux SDK and a C++23 reference compiler.

```sh
python3 dev/tests/native_s40_nested_initializer_lists_cli.py \
    --compiler "$SDK/bin/cxc" --directory "$WORK/lists" --host-cxx g++
python3 dev/tests/native_s40_constructor_shared_returns_cli.py \
    --compiler "$SDK/bin/cxc" --directory "$WORK/returns"
```

The optional `--runner` for the selected tools and executables must preserve absolute paths, working directory, all arguments and exit status. A cross-compiled reference executable can use a separate `--host-runner`. No selected headers are replaced. The check covers ordinary Native, including the selected exception runtime. It does not establish a Strict result or a complete CX build.

## Selected SDK 6u reference run

At each of `-O0` with `.obj` and `-O2` with `.o`, 24 list shapes in two catch configurations exercised 1,470 paths, including 1,374 exceptions. The combined traces matched all 33,047 bytes from GCC 15.2.0. The shared-return and filesystem programs returned 42 in both configurations. The compiler also rejected a deleted copy, a narrowing conversion, a constructor returning a value, and a return in its function-try-block handler.
