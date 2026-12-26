#include <limits>
#include <cstddef>
#include <cstdint>
using std::numeric_limits;
static_assert(numeric_limits<bool>::min()==false && numeric_limits<bool>::max()==true);
static_assert(numeric_limits<signed char>::min()==-128 && numeric_limits<signed char>::max()==127);
static_assert(numeric_limits<unsigned char>::max()==255 && numeric_limits<unsigned char>::digits==8);
static_assert(numeric_limits<char>::is_signed == (static_cast<char>(-1)<0));
static_assert(numeric_limits<short>::min()==-32768 && numeric_limits<short>::max()==32767);
static_assert(numeric_limits<unsigned short>::max()==65535 && numeric_limits<unsigned short>::digits10==4);
static_assert(numeric_limits<int>::min()==(-2147483647-1) && numeric_limits<int>::max()==2147483647);
static_assert(numeric_limits<unsigned int>::max()==4294967295u && numeric_limits<unsigned int>::is_modulo);
static_assert(numeric_limits<long>::lowest()==(-9223372036854775807L-1L) && numeric_limits<long>::digits==63);
static_assert(numeric_limits<unsigned long>::max()==18446744073709551615ul && numeric_limits<unsigned long>::digits10==19);
static_assert(numeric_limits<long long>::min()==(-9223372036854775807LL-1LL));
static_assert(numeric_limits<unsigned long long>::max()==18446744073709551615ull);
static_assert(numeric_limits<std::size_t>::max()==18446744073709551615ul);
static_assert(numeric_limits<std::uint64_t>::max()==18446744073709551615ul);
static_assert(numeric_limits<float>::digits==24 && numeric_limits<float>::max_digits10==9);
static_assert(numeric_limits<double>::digits==53 && numeric_limits<double>::max_digits10==17);
static_assert(numeric_limits<long double>::digits==64 && numeric_limits<long double>::max_digits10==21);
static_assert(numeric_limits<float>::min_exponent==-125 && numeric_limits<float>::max_exponent==128);
static_assert(numeric_limits<double>::min_exponent==-1021 && numeric_limits<double>::max_exponent==1024);
static_assert(numeric_limits<long double>::min_exponent==-16381 && numeric_limits<long double>::max_exponent==16384);
static_assert(numeric_limits<float>::min_exponent10==-37 && numeric_limits<float>::max_exponent10==38);
static_assert(numeric_limits<double>::min_exponent10==-307 && numeric_limits<double>::max_exponent10==308);
static_assert(numeric_limits<long double>::min_exponent10==-4931 && numeric_limits<long double>::max_exponent10==4932);

unsigned long long limit_u64() noexcept { return numeric_limits<unsigned long long>::max(); }
int limit_i32() noexcept { return numeric_limits<int>::lowest(); }
float limit_float() noexcept { return numeric_limits<float>::max(); }
double limit_double() noexcept { return numeric_limits<double>::min(); }
float tiny_float() noexcept { return numeric_limits<float>::denorm_min(); }
double tiny_double() noexcept { return numeric_limits<double>::denorm_min(); }
float infinity_float() noexcept { return numeric_limits<float>::infinity(); }
double quiet_double() noexcept { return numeric_limits<double>::quiet_NaN(); }
float signaling_float() noexcept { return numeric_limits<float>::signaling_NaN(); }
int main() {
    if(limit_u64()!=18446744073709551615ull)return 1;
    if(limit_i32()!=(-2147483647-1))return 2;
    if(__builtin_bit_cast(unsigned int,limit_float())!=0x7f7fffffu)return 3;
    if(__builtin_bit_cast(unsigned long long,limit_double())!=0x0010000000000000ull)return 4;
    if(__builtin_bit_cast(unsigned int,tiny_float())!=1u)return 5;
    if(__builtin_bit_cast(unsigned long long,tiny_double())!=1ull)return 6;
    if(__builtin_bit_cast(unsigned int,infinity_float())!=0x7f800000u)return 7;
    const auto q=__builtin_bit_cast(unsigned long long,quiet_double());
    if((q&0x7ff8000000000000ull)!=0x7ff8000000000000ull)return 8;
    const auto s=__builtin_bit_cast(unsigned int,signaling_float());
    if((s&0x7fc00000u)!=0x7f800000u || (s&0x003fffffu)==0u)return 9;
    return 42;
}
