template<class T,template<class> concept P> struct Tag {};
template<class... T,template<class> concept... C> int invalid(Tag<T,C>...) requires (C<T> && ...);
