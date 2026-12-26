// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
int main() { return std::getenv("UNSUPPORTED") ? 1 : 0; }
