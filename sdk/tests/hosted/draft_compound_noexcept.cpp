// P3822R2
template<class F, bool MustNotThrow>
concept CanCall = requires(F f) { { f() } noexcept(MustNotThrow); };
struct Checked { int operator()() const noexcept { return 42; } };
struct Other { void operator()() const {} };
static_assert(CanCall<Checked, true> && CanCall<Other, false> && !CanCall<Other, true>);
int main(){return Checked{}() != 42;}
