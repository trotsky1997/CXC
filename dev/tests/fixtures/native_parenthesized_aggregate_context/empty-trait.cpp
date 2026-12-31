// SPDX-License-Identifier: Apache-2.0
namespace probe {
template<class T> struct Empty {};
}
static_assert(__is_constructible(probe::Empty<unsigned long>,const int&,double&&));
