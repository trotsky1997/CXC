// SPDX-License-Identifier: Apache-2.0
#include <array>
// Floating partial ordering is outside the selected integral comparison.
int main(){std::array<double,2> a{{1.0,2.0}},b{{1.0,3.0}};return a<b;}
