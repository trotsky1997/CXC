// SPDX-License-Identifier: Apache-2.0
#include <thread>
void bad(std::thread& source) { std::thread copy(source); }
