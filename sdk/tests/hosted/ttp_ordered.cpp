template<class T> concept A=sizeof(T)>=1;
template<class T> concept B=A<T> && sizeof(T)<=8;
template<class T> concept C=alignof(T)>=1;
template<class T> concept D=C<T> && alignof(T)<=8;
template<class T,template<class> concept... Pred> concept All=(Pred<T>&&...);
template<class T> requires All<T,A,C> constexpr int pick(T){return 1;}
template<class T> requires All<T,B,D> constexpr int pick(T){return 2;}
static_assert(pick(42)==2);
