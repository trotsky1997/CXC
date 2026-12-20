struct A {A(const A&)=delete; void operator++(){} A operator++(int)=default;}; template<class T> concept Post = requires(T t){t++;}; static_assert(!Post<A>);
