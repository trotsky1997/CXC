// SPDX-License-Identifier: Apache-2.0
#include <memory>
struct Dispose {Dispose() noexcept{} Dispose(const Dispose&) noexcept(false){} void operator()(int*) noexcept {}};
int main(){Dispose deleter;std::unique_ptr<int,Dispose> owner(nullptr,deleter);return 1;}
