// SPDX-License-Identifier: Apache-2.0
#include <exception>
int main(){auto p=std::current_exception();return p?1:42;}
