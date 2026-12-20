template<class T> concept Small = sizeof(T)<=8;
template<class T, template<class> concept P> concept Apply=P<T>;
template<class T, template<class> concept C,template<class,template<class> concept> concept F>
requires F<T,C> constexpr int run(){return 12;}
static_assert(run<int,Small,Apply>()==12);
