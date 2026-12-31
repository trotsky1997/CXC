// SPDX-License-Identifier: Apache-2.0
#include <functional>
int main(){int a=1,b=2;return std::less<>{}(&a,&b)?1:2;}
