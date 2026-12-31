// SPDX-License-Identifier: Apache-2.0
#include <memory>
int main(){std::unique_ptr<int> first;std::unique_ptr<int> copied(first);return 1;}
