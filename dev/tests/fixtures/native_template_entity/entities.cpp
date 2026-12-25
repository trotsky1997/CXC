using I = int;
template<class T = int> struct Box { using payload = T; };
using A = Box<>;
using B = Box<I>;
using C = Box<unsigned int>;
using IA = A::payload;
using IC = C::payload;
template<class T> T identity(T value) { return value; }
int first() { return identity(42); }
int again() { return identity<I>(42); }
bool flags() { return identity(true); }
template<int N> int literal() { return N; }
int number() { return literal<9>(); }
int number_again() { return literal<9>(); }
