// SPDX-License-Identifier: Apache-2.0
#include "cx.hpp"
int main() {
    for (int i=0;i<32;++i) {
        const auto token=cx::nonce();
        if(token.size()!=24)return 1;
        for(char c:token)if(!(c>='0'&&c<='9') && !(c>='a'&&c<='f'))return 2;
    }
    return 42;
}
