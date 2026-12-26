// SPDX-License-Identifier: Apache-2.0
#include <stdexcept>
int main(){try{throw std::out_of_range("wrong");}
catch(std::out_of_range&){return 42;}return 2;}
