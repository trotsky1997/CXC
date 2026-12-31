// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
struct Missing { Missing() = delete; };
int main() { std::unordered_map<unsigned, Missing> values; (void)values[1]; }
