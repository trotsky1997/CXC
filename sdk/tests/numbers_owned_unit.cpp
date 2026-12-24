// SPDX-License-Identifier: Apache-2.0
#include <numbers>
#include <type_traits>

static_assert(__cpp_lib_math_constants >= 201907L);

namespace
{
template<class T>
concept has_pi = requires { std::numbers::pi_v<T>; };

static_assert(has_pi<float> && has_pi<double> && has_pi<long double>);
static_assert(!has_pi<int> && !has_pi<bool> && !has_pi<void>);

#define CX_CHECK_NUMBER(name, literal) \
  static_assert(std::is_same_v<decltype(std::numbers::name), const double>); \
  static_assert(std::is_same_v<decltype(std::numbers::name##_v<float>), const float>); \
  static_assert(std::is_same_v<decltype(std::numbers::name##_v<long double>), const long double>); \
  static_assert(std::numbers::name##_v<float> == static_cast<float>(literal)); \
  static_assert(std::numbers::name##_v<double> == static_cast<double>(literal)); \
  static_assert(std::numbers::name##_v<long double> == literal); \
  static_assert(std::numbers::name == std::numbers::name##_v<double>)

CX_CHECK_NUMBER(e, 2.718281828459045235360287471352662498L);
CX_CHECK_NUMBER(log2e, 1.442695040888963407359924681001892137L);
CX_CHECK_NUMBER(log10e, 0.434294481903251827651128918916605082L);
CX_CHECK_NUMBER(pi, 3.141592653589793238462643383279502884L);
CX_CHECK_NUMBER(inv_pi, 0.318309886183790671537767526745028724L);
CX_CHECK_NUMBER(inv_sqrtpi, 0.564189583547756286948079451560772586L);
CX_CHECK_NUMBER(ln2, 0.693147180559945309417232121458176568L);
CX_CHECK_NUMBER(ln10, 2.302585092994045684017991454684364208L);
CX_CHECK_NUMBER(sqrt2, 1.414213562373095048801688724209698079L);
CX_CHECK_NUMBER(sqrt3, 1.732050807568877293527446341505872367L);
CX_CHECK_NUMBER(inv_sqrt3, 0.577350269189625764509148780501957456L);
CX_CHECK_NUMBER(egamma, 0.577215664901532860606512090082402431L);
CX_CHECK_NUMBER(phi, 1.618033988749894848204586834365638118L);
#undef CX_CHECK_NUMBER

static_assert(std::numbers::sqrt2 * std::numbers::sqrt2 > 1.99999999999999);
static_assert(std::numbers::sqrt2 * std::numbers::sqrt2 < 2.00000000000001);
static_assert(std::numbers::pi * std::numbers::inv_pi > 0.99999999999999);
static_assert(std::numbers::pi * std::numbers::inv_pi < 1.00000000000001);
static_assert(std::numbers::phi * std::numbers::phi > std::numbers::phi + 0.99999999999999);
static_assert(std::numbers::phi * std::numbers::phi < std::numbers::phi + 1.00000000000001);
}

int main() { return 0; }
