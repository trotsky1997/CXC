// PA30 README (hosted inline bodies): a computed goto whose target calls an
// unimplemented reserved builtin defers the wrapper; the wrapper is emitted,
// so the call is rejected.
// expect compile REJECT
inline void wrapper(int value) { goto *__builtin_nonexistent_target(value); }
int main() { wrapper(1); }
