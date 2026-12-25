template<class T> concept Base = sizeof(T) > 0;
template<class T> concept Wide = Base<T> && (sizeof(T) > 1);
template<Base T> T select(T value) { return value; }
template<Wide T> int select(T) { return 42; }
int wide() { return select(7); }
bool small() { return select(true); }
int repeated() { return select<int>(7); }
template<class T> T chosen(T value) { return value; }
template<> int chosen<int>(int) { return 42; }
int explicit_instance() { return chosen(7); }

template<class T> struct Form { using payload = bool; };
template<class T> struct Form<T*> { using payload = int; };
template<class T> struct Form<const T*> { using payload = unsigned int; };
template<> struct Form<bool> { using payload = long; };
using Primary = Form<int>;
using Pointer = Form<int*>;
using ConstPointer = Form<const int*>;
using Explicit = Form<bool>;
using PrimaryType = Primary::payload;
using PointerType = Pointer::payload;
using ConstPointerType = ConstPointer::payload;
using ExplicitType = Explicit::payload;
