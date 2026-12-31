// SPDX-License-Identifier: Apache-2.0
#include "vendor_error.hpp"
#include <type_traits>
#include <utility>
bool same(const char* a,const char* b){
    if(!a||!b)return false;
    for(int i=0;i<80;++i){if(a[i]!=b[i])return false;if(a[i]==0)return true;}
    return false;
}
int main(){
    static_assert(noexcept(std::exception()));
    static_assert(noexcept(std::declval<std::exception&>().~exception()));
    static_assert(noexcept(std::declval<const std::exception&>().what()));
    std::exception base;
    std::exception copied_base(base),assigned;
    assigned=copied_base;
    if(!same(base.what(),"std::exception")||!same(assigned.what(),base.what()))return 1;
    {
        ParseError original(17,"actual copied message");
        ParseError copied(original);
        if(original.id!=17||copied.id!=17||!same(copied.what(),"actual copied message"))return 2;
        // Real message owner copy shares selected provider ownership,
        // not a borrowed temporary string. Base virtual dispatch.
        const std::exception& abstract_view=copied;
        if(!same(abstract_view.what(),original.what()))return 3;
        try{raise_copy(copied);return 4;}
        catch(const ParseError& error){
            if(error.id!=17||!same(error.what(),"actual copied message"))return 5;
        }catch(...){return 6;}
        if(unwound!=43||!same(original.what(),"actual copied message")||
           !same(copied.what(),"actual copied message"))return 7;
        std::exception sliced=original;
        if(!same(sliced.what(),"std::exception"))return 8;
    }
    try{raise_new(42,"actual new message");return 9;}
    catch(const std::exception& error){
        if(!same(error.what(),"actual new message"))return 10;
    }catch(...){return 11;}
    if(unwound!=4321)return 12;
    try{throw std::exception{};}catch(const std::exception& error){
        if(!same(error.what(),"std::exception"))return 13;
        return 42;
    }
    return 14;
}
