#include <cstdint>
struct V { int* volatile value; };
int* load(V& obj) { return obj.value; }
void store(V& obj, int* p) { obj.value = p; }
int* decode(std::uintptr_t bits) { return reinterpret_cast<int*>(bits); }
int main() { int x=8; V v{}; store(v, &x); return *load(v) != 8 || decode(reinterpret_cast<std::uintptr_t>(&x))!=&x; }
