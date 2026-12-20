// A failed parameter substitution in a trailing requires-expression
// must not corrupt the sizes of later, unrelated template arguments.
template<typename> struct Box {};
template<typename T>
void change(Box<T>* a, typename Box<T>::delta v)
    requires requires { a->change(v); };
template<class T> concept CanChange = requires(T& t) {change(&t,1);};
static_assert(!CanChange<Box<bool>>);
template<class T> struct Wrap {T value;};
static_assert(sizeof(Wrap<double>)==sizeof(double));
static_assert(sizeof(Wrap<void*>)==sizeof(void*));
