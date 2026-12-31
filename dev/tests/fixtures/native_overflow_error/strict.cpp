// SPDX-License-Identifier: Apache-2.0
#include <stdexcept>
int main(){try{throw std::overflow_error("wrong");}
catch(std::overflow_error&){return 42;}return 2;}
