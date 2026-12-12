// PA7 README (requires-expressions): an invalid GNU vector size on a
// requires-expression parameter is an invalid substitution, so the template
// requirement is false, with a pointer, reference or array declarator too.
template<class T> concept Pointer = requires (int* p __attribute__((vector_size(3)))) { p; };
template<class T> concept Reference = requires (int& r __attribute__((vector_size(3)))) { r; };
template<class T> concept Array = requires (int a[2] __attribute__((vector_size(3)))) { a; };
static_assert(!Pointer<int> && !Reference<int> && !Array<int>, "");
int main() { return 0; }
