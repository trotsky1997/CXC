// SPDX-License-Identifier: Apache-2.0
#include <string>
struct Convertible { operator std::string() const { return "text"; } };
bool test(const std::string& value) { return value == Convertible{}; }
