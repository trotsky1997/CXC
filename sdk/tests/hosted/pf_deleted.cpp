struct A { A operator++(int)=default; }; template<class T> concept Post = requires(T t){t++;}; static_assert(!Post<A>);
