#if !defined(__cpp_modules) || __cpp_modules < 201907L
#error private module fragments not advertised
#endif
export module cx.secret;
export struct Hidden;
export Hidden *make_hidden(int);
export int read_hidden(const Hidden *);
export void release(Hidden *);
export constexpr int base = 12;
export inline int inc(int x){return x + 1;}
export template<class T> constexpr T twice(T t){return t+t;}
export int after_init();
module :private;
namespace state {
  int count=inc(40);
}
struct Hidden { int secret; };
Hidden *make_hidden(int x){return new Hidden{inc(x)};}
int read_hidden(const Hidden *p){return p->secret;}
void release(Hidden *p){delete p;}
int after_init(){ return state::count; }
