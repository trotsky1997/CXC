// SPDX-License-Identifier: Apache-2.0
#include <regex>
int main(){const char text[]="aa";std::cregex_iterator it(text,text+2,std::regex("a"));return 0;}
