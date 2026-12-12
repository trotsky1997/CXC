// PA30 README (hosted inline bodies): a local class's bit-field width that
// calls an unimplemented reserved builtin defers the wrapper like any other
// expression in its body; the wrapper is emitted, so the call is rejected.
// expect compile REJECT
inline int wrapper(int value)
{
  struct { int field : __builtin_nonexistent_width(value); } local;
  return 0;
}
int main() { return wrapper(1); }
