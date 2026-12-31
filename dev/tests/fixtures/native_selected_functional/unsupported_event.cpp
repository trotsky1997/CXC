// SPDX-License-Identifier: Apache-2.0
#include <functional>
enum class Event : int { value };
struct Context {};
int main(){std::function<bool(int,Event,Context&)> other;return 1;}
