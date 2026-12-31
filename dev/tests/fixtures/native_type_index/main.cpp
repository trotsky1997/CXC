// SPDX-License-Identifier: Apache-2.0
#include "identity.hpp"
namespace { struct Private {}; }
int main() {
    std::type_index current(typeid(Shared));
    auto peer = shared_record();
    if (current != peer || current < peer || peer < current) return 1;
    if (current.hash_code() != hash_record() || !current.name()[0]) return 2;
    if (typeid(int) != typeid(const int&) || shared_integer() != std::type_index(typeid(int))) return 3;
    if (shared_void() != std::type_index(typeid(void))) return 4;
    if (shared_integer() == current || ((current < shared_integer()) == (shared_integer() < current))) return 5;
    const auto here = std::type_index(typeid(Private));
    const auto there = local_record();
    if (here == there || ((here < there) == (there < here))) return 6;
    Derived derived;
    if (dynamic_record(derived) != std::type_index(typeid(Derived)) ||
        dynamic_record(derived) == std::type_index(typeid(Base))) return 7;
    if (std::hash<std::type_index>{}(here) != here.hash_code()) return 8;
    return 42;
}
