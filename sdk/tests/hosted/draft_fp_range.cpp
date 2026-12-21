#include <limits>
#include <cmath>
using L = std::numeric_limits<double>;
static_assert(L::is_iec559 && L::has_infinity);
static_assert(L::infinity()+1.0==L::infinity());
static_assert(-L::infinity()*1.0 < L::lowest());
static_assert(L::max()*1.0 == L::max());
int main(){
    volatile double value = L::max();
    double pos = value*2.0, neg = value*-2.0;
    return pos!=L::infinity() || neg!=-L::infinity() || !std::isnan(pos+neg);
}
