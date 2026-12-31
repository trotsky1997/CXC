// SPDX-License-Identifier: Apache-2.0
#include "identity.hpp"
namespace { struct Private {}; }
std::type_index shared_record() { return typeid(Shared); }
std::type_index shared_integer() { return typeid(const int&); }
std::type_index shared_void() { return typeid(void); }
std::type_index local_record() { return typeid(Private); }
std::type_index dynamic_record(const Base& value) { return typeid(value); }
std::size_t hash_record() { return std::hash<std::type_index>{}(typeid(Shared)); }
