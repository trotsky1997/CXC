// SPDX-License-Identifier: Apache-2.0
#include <cx/type_traits_core.hpp>
namespace model {struct Payload{int value;};struct Wrapper{int value;};}
namespace selected {
template<class T> struct Owner {
    template<class U> static int copy_at(const U&) {
        static_assert(cx::rt::is_same<T,cx::rt::remove_cv_t<U>>::value);
        return 42;
    }
};
}
int main(){const model::Payload value{17};return selected::Owner<model::Payload>::copy_at(value);}
