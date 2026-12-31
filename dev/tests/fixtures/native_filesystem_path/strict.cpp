// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
int main(){return std::filesystem::current_path().empty()?1:42;}
