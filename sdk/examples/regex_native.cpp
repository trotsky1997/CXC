// SPDX-License-Identifier: Apache-2.0
#include <regex>
#include <iostream>
#include <string>
int main(){
    std::regex filename("^([a-z][a-z0-9_-]*)\\.(cpp|hpp)$",std::regex_constants::ECMAScript|std::regex_constants::icase);
    for(const std::string name:{std::string("model.cpp"),std::string("types.hpp"),std::string("readme.md")}){
        std::smatch match;
        if(std::regex_match(name,match,filename))std::cout<<match[1].str()<<" -> "<<match[2].str()<<'\n';
    }
}
