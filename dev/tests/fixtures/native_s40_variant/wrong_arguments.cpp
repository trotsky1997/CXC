// SPDX-License-Identifier: Apache-2.0
#include <variant>
void reject() { std::variant<int,double> x(std::in_place_type<int>, "x"); }
