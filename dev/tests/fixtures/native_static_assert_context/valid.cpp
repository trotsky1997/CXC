// SPDX-License-Identifier: Apache-2.0
namespace selected {template<class T> struct Valid {static_assert(sizeof(T)>0);};}
int main(){selected::Valid<bool> object;return 42;}
