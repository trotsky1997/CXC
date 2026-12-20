template<class T> concept A=sizeof(T)>0;
template<class T> concept B=A<T> && sizeof(T)<8;
template<class T,template<class> concept Pred> concept Apply=Pred<T>;
template<class T> requires Apply<T,A> constexpr int f(T){return 1;}
template<class T> requires Apply<T,B> constexpr int f(T){return 2;}
static_assert(f(42)==2);
