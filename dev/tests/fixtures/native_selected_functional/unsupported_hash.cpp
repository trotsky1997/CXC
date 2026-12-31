// SPDX-License-Identifier: Apache-2.0
#include <functional>
int main(){return std::hash<float>{}(1.0f)==1?1:2;}
