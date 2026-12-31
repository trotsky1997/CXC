// SPDX-License-Identifier: Apache-2.0
#include <valarray>
int main(){std::valarray<int> a(3);return a[std::slice(0,1,1)][0];}
