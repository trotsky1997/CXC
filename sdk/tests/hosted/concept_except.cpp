template<class T,bool Noexcept> concept Callable = requires(T t){{t()}noexcept(Noexcept);};
struct F{void operator()() noexcept;};struct G{void operator()();};
static_assert(__cpp_concepts >= 202606L && Callable<F,true> && Callable<G,false> && !Callable<G,true>);
