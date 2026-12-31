// SPDX-License-Identifier: Apache-2.0
#include <variant>
struct Mixed {
    int operator()(int) const {return 1;}
    double operator()(double) const {return 2.0;}
};
int main(){ std::variant<int,double> value; return std::visit(Mixed{},value); }
