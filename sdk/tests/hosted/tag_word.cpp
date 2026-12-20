#include <memory>
#include <cstdint>
struct alignas(8) S { int n; };
using P = std::pointer_tag_pair<S*, 3>;
static_assert(sizeof(P)==sizeof(void*));
constexpr bool check() {
 S s{42};
 P p(&s, 6);
 return p.tag()==6 && p.pointer()==&s && p.pointer()->n==42;
}
static_assert(check());
S global{9};
constexpr P published(&global,3);
static_assert(published.pointer()==&global && published.tag()==3);
int main(){
 auto q=P::from_tagged(published.tagged_pointer());
 return q.tag()!=3 || q.pointer()!=&global || q.pointer()->n!=9 || !check();
}
