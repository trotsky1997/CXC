#include <limits>
using std::numeric_limits;
static_assert(numeric_limits<long double>::min()==0x1p-16382L);
static_assert(numeric_limits<long double>::max()==0x1.fffffffffffffffep16383L);
static_assert(numeric_limits<long double>::lowest()==-0x1.fffffffffffffffep16383L);
static_assert(numeric_limits<long double>::epsilon()==0x1p-63L);
static_assert(numeric_limits<long double>::denorm_min()==0x1p-16445L);
int main() {
    // Actual x87 return/comparison ABI, not merely a host constant check.
    long double x=numeric_limits<long double>::min();
    long double y=numeric_limits<long double>::denorm_min();
    if(!(y>0.0L && y<x))return 1;
    if(!(numeric_limits<long double>::lowest()<0.0L))return 2;
    if(!(numeric_limits<long double>::infinity()>numeric_limits<long double>::max()))return 3;
    long double q=numeric_limits<long double>::quiet_NaN();
    if(q==q)return 4;
    return 42;
}
