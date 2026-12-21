// P4206R0
#include <type_traits>
#include <utility>
static_assert(__cpp_lib_constant_wrapper >= 202606L);
template<int N> constexpr int unwrap(std::constant_wrapper<N>){return N;}
static_assert(unwrap(std::cw<40> + std::cw<2>) == 42);
int main(){return unwrap(std::cw<42>) != 42;}
