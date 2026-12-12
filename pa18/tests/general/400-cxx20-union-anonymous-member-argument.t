// A union argument whose active member is an anonymous struct names that
// member by the struct's first named member (Itanium ABI 5.1.6).
union Value { struct { int : 3; int first; int second; }; long other; };
template<Value V> int pick() { return 0; }
int main() { return pick<Value{{1}}>() + pick<Value{{1, 2}}>() + pick<Value{.other = 3}>() + pick<Value{}>(); }
