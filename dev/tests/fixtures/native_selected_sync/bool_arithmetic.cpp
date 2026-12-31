// SPDX-License-Identifier: Apache-2.0
#include <atomic>
void bad(std::atomic<bool>& bit) { bit.fetch_add(true); }
