// SPDX-License-Identifier: Apache-2.0
#include <version>
#ifdef __cpp_lib_ios_noreplace
#error "C++20 must not advertise the C++23 feature"
#endif
int main() { return 42; }
