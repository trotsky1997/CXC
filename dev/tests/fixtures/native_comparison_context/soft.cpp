// SPDX-License-Identifier: Apache-2.0
struct NoComparison { int value; };
template<class T> constexpr auto probe(const T& a,int)->decltype(a==a){return true;}
template<class T> constexpr bool probe(const T&,long){return false;}
static_assert(!probe(NoComparison{1},0));
static_assert(probe(1,0));
int main(){return 42;}
