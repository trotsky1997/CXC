// SPDX-License-Identifier: Apache-2.0
#include <thread>
void unsupported(std::thread& worker) { worker.detach(); }
