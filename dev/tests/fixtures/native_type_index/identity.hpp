// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <typeindex>
struct Shared {};
struct Base { virtual ~Base() = default; };
struct Derived final : Base {};
std::type_index shared_record();
std::type_index shared_integer();
std::type_index shared_void();
std::type_index local_record();
std::type_index dynamic_record(const Base&);
std::size_t hash_record();
