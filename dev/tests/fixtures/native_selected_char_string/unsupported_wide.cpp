// SPDX-License-Identifier: Apache-2.0
#include <string>
int main() {
    std::basic_string<wchar_t> unavailable;
    return unavailable.size() != 0;
}
