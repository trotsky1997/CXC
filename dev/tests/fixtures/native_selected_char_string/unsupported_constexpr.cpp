// SPDX-License-Identifier: Apache-2.0
#include <string>
constexpr std::string unavailable("heap-backed");
int main() { return unavailable.size() != 0; }
