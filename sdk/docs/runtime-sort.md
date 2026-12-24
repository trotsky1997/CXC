# Freestanding `qsort` and `bsearch`

The cxlibc runtime provides the C ABI functions `qsort` and `bsearch` from `sdk/runtime/sort.cpp`. Their comparator has the C calling convention and signature `int compare(const void *, const void *)`.

`qsort` sorts the supplied array in place using heapsort. It uses constant auxiliary storage and performs byte-wise object swaps, so the element width need not match an aligned machine word. `bsearch` performs a binary search over an array already sorted according to the same comparator and returns a pointer to a matching element or null when none is found.

A count below two, or a zero element width, causes `qsort` to return without touching memory. `bsearch` returns null for a zero count or width. For nonempty arrays, callers must provide valid storage for `count * width` bytes and a valid comparator. The comparator must define a consistent ordering; this is a caller precondition. The implementation does not allocate memory or use recursion.
