template<class T,template<class> concept... P> concept All=(P<T>&&...);
template<class T,template<class> concept... P> concept Any=(P<T>||...);
static_assert(All<int> && !Any<int>);
