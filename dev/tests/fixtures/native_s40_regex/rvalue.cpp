// SPDX-License-Identifier: Apache-2.0
#include <regex>
int main(){std::smatch m; return std::regex_search(std::string("a"),m,std::regex("a"));}
