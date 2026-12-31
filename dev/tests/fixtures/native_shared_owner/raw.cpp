// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_shared_ptr.hpp"
int main(){int value=42;std::shared_ptr<int> impossible(&value);return 1;}
