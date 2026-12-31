// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_shared_ptr.hpp"
struct Pending;
std::shared_ptr<const Pending> take(Pending* object) {
    return std::shared_ptr<const Pending>(object);
}
