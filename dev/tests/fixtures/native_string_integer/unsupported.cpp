// SPDX-License-Identifier: Apache-2.0
#include <string>
struct Ambiguous {
    operator double() const { return 1.5; }
    operator long double() const { return 1.5L; }
};
int main() { return static_cast<int>(std::to_string(Ambiguous{}).size()); }
