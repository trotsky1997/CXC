// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
namespace before {
template<class T> concept HasHook = requires { find_hook(std::type_identity<T>{}); };
template<class T> struct Resolve { static constexpr int value = 41; };
template<HasHook T> struct Resolve<T> { static constexpr int value = 0; };
}
namespace app {struct Data {}; }
namespace before {
int find_hook(std::type_identity<app::Data>);
}
static_assert(!before::HasHook<app::Data>);
int main(){return before::Resolve<app::Data>::value + 1;}
