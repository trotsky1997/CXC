// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
enum class Scoped:unsigned { x };
static_assert(std::is_integral_v<Scoped>);
int main(){return 42;}
