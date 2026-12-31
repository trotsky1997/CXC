// SPDX-License-Identifier: Apache-2.0
#include <functional>
int function(){return 42;}
int main(){return std::less<int(*)()>{}(&function,&function);}
