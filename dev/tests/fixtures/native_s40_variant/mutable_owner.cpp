// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <string>
int main(){ std::string value; std::span<std::string> view(&value,1); return view.size(); }
