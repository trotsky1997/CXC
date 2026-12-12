// An invalid type-id in a template argument of a local parameter's dependent
// array bound is an invalid substitution: the template requirement is false.
template<class T> struct Holder { static const int value = 1; };
template<class T> concept Sized = requires (int a[Holder<int&[1]>::value + sizeof(T)]) { a; };
template<class T> concept Aligned = requires (int a[Holder<int&[1]>::value + alignof(T)]) { a; };
template<class T> concept Pointer = requires (int a[sizeof(Holder<int&[1]>) + sizeof(T*)]) { a; };
bool sized = Sized<int>;
bool aligned = Aligned<int>;
bool pointer = Pointer<int>;
