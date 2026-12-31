// SPDX-License-Identifier: Apache-2.0
#include <cx/native_char_traits.hpp>
int main() {
    using Traits=std::char_traits<char>;
    if(Traits::eof()!=-1||Traits::not_eof(Traits::eof())!=0)return 1;
    for(unsigned i=0;i<256;++i) {
        const auto c=static_cast<char>(static_cast<unsigned char>(i));
        const int e=Traits::to_int_type(c);
        if(e!=static_cast<int>(i)||Traits::eq_int_type(e,Traits::eof())||
           !Traits::eq_int_type(e,static_cast<int>(i))||Traits::not_eof(e)!=e)return 2;
    }
    if(Traits::not_eof(-2)!=-2)return 3;
    return 42;
}
