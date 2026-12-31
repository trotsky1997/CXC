// SPDX-License-Identifier: Apache-2.0
#include <system_error>
int main(){std::error_code code(2,std::system_category());return code.message().empty()?1:42;}
