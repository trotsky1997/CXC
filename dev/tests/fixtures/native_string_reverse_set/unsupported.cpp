// SPDX-License-Identifier: Apache-2.0
#include <string>
struct Unrelated {};
int main(){std::string s("abc");return static_cast<int>(s.find_last_of(Unrelated{}));}
