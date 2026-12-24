// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cmath>
#include <limits>
#include <type_traits>

namespace std {

template<class T>
class complex {
    static_assert(is_same_v<T, float> || is_same_v<T, double> || is_same_v<T, long double>,
                  "cx::complex supports float, double, and long double");

    T real_{};
    T imag_{};

public:
    using value_type = T;

    constexpr complex() noexcept = default;
    constexpr complex(T real, T imag = T{}) noexcept : real_(real), imag_(imag) {}

    template<class U>
    constexpr explicit complex(const complex<U>& other) noexcept
        : real_(static_cast<T>(other.real())), imag_(static_cast<T>(other.imag())) {}

    constexpr T real() const noexcept { return real_; }
    constexpr T imag() const noexcept { return imag_; }
    constexpr void real(T value) noexcept { real_ = value; }
    constexpr void imag(T value) noexcept { imag_ = value; }

    constexpr complex& operator+=(const complex& rhs) noexcept { real_ += rhs.real_; imag_ += rhs.imag_; return *this; }
    constexpr complex& operator-=(const complex& rhs) noexcept { real_ -= rhs.real_; imag_ -= rhs.imag_; return *this; }
    constexpr complex& operator*=(const complex& rhs) noexcept {
        T r = real_ * rhs.real_ - imag_ * rhs.imag_;
        T i = real_ * rhs.imag_ + imag_ * rhs.real_;
        real_ = r; imag_ = i; return *this;
    }
    complex& operator/=(const complex& rhs) noexcept {
        // Smith's scaled division avoids unnecessary overflow in the denominator.
        if (abs(rhs.real_) >= abs(rhs.imag_)) {
            T ratio = rhs.imag_ / rhs.real_;
            T denom = rhs.real_ + rhs.imag_ * ratio;
            T r = (real_ + imag_ * ratio) / denom;
            T i = (imag_ - real_ * ratio) / denom;
            real_ = r; imag_ = i;
        } else {
            T ratio = rhs.real_ / rhs.imag_;
            T denom = rhs.imag_ + rhs.real_ * ratio;
            T r = (real_ * ratio + imag_) / denom;
            T i = (imag_ * ratio - real_) / denom;
            real_ = r; imag_ = i;
        }
        return *this;
    }
    constexpr complex& operator+=(T rhs) noexcept { real_ += rhs; return *this; }
    constexpr complex& operator-=(T rhs) noexcept { real_ -= rhs; return *this; }
    constexpr complex& operator*=(T rhs) noexcept { real_ *= rhs; imag_ *= rhs; return *this; }
    constexpr complex& operator/=(T rhs) noexcept { real_ /= rhs; imag_ /= rhs; return *this; }
};

template<class T> constexpr complex<T> operator+(complex<T> a, const complex<T>& b) noexcept { return a += b; }
template<class T> constexpr complex<T> operator-(complex<T> a, const complex<T>& b) noexcept { return a -= b; }
template<class T> constexpr complex<T> operator*(complex<T> a, const complex<T>& b) noexcept { return a *= b; }
template<class T> inline complex<T> operator/(complex<T> a, const complex<T>& b) noexcept { return a /= b; }
template<class T> constexpr complex<T> operator+(complex<T> a) noexcept { return a; }
template<class T> constexpr complex<T> operator-(complex<T> a) noexcept { return {-a.real(), -a.imag()}; }
template<class T> constexpr complex<T> operator+(complex<T> a, T b) noexcept { return a += b; }
template<class T> constexpr complex<T> operator+(T a, complex<T> b) noexcept { return b += a; }
template<class T> constexpr complex<T> operator-(complex<T> a, T b) noexcept { return a -= b; }
template<class T> constexpr complex<T> operator-(T a, const complex<T>& b) noexcept { return {a - b.real(), -b.imag()}; }
template<class T> constexpr complex<T> operator*(complex<T> a, T b) noexcept { return a *= b; }
template<class T> constexpr complex<T> operator*(T a, complex<T> b) noexcept { return b *= a; }
template<class T> constexpr complex<T> operator/(complex<T> a, T b) noexcept { return a /= b; }
template<class T> inline complex<T> operator/(T a, const complex<T>& b) noexcept { return complex<T>(a) /= b; }
template<class T> constexpr bool operator==(const complex<T>& a, const complex<T>& b) noexcept { return a.real() == b.real() && a.imag() == b.imag(); }
template<class T> constexpr bool operator==(const complex<T>& a, T b) noexcept { return a.real() == b && a.imag() == T{}; }
template<class T> constexpr bool operator==(T a, const complex<T>& b) noexcept { return b == a; }

template<class T> constexpr T real(const complex<T>& z) noexcept { return z.real(); }
template<class T> constexpr T imag(const complex<T>& z) noexcept { return z.imag(); }
template<class T> constexpr complex<T> conj(const complex<T>& z) noexcept { return {z.real(), -z.imag()}; }
template<class T> constexpr T norm(const complex<T>& z) noexcept { return z.real()*z.real() + z.imag()*z.imag(); }
template<class T> inline T abs(const complex<T>& z) noexcept { using std::hypot; return hypot(z.real(), z.imag()); }
template<class T> inline T arg(const complex<T>& z) noexcept { using std::atan2; return atan2(z.imag(), z.real()); }
template<class T> inline complex<T> polar(T rho, T theta = T{}) noexcept { using std::cos; using std::sin; return {rho*cos(theta), rho*sin(theta)}; }
template<class T> inline complex<T> proj(const complex<T>& z) noexcept {
    if (isinf(z.real()) || isinf(z.imag())) return {numeric_limits<T>::infinity(), copysign(T{}, z.imag())};
    return z;
}
template<class T> inline complex<T> exp(const complex<T>& z) noexcept { using std::exp; using std::cos; using std::sin; T e=exp(z.real()); return {e*cos(z.imag()), e*sin(z.imag())}; }
template<class T> inline complex<T> log(const complex<T>& z) noexcept { using std::log; return {log(abs(z)), arg(z)}; }
template<class T> inline complex<T> sqrt(const complex<T>& z) noexcept {
    T x=z.real(), y=z.imag();
    if (x == T{} && y == T{}) return {T{}, y};
    T r=abs(z);
    if (x >= T{}) { T t=sqrt((r+x)/T(2)); return {t, y/(T(2)*t)}; }
    T t=sqrt((r-x)/T(2)); return {abs(y)/(T(2)*t), copysign(t,y)};
}
template<class T> inline complex<T> sin(const complex<T>& z) noexcept {
    const T positive=std::exp(z.imag()),negative=std::exp(-z.imag());
    const T hyperbolic_cosine=(positive+negative)/T(2),hyperbolic_sine=(positive-negative)/T(2);
    return {std::sin(z.real())*hyperbolic_cosine,std::cos(z.real())*hyperbolic_sine};
}
template<class T> inline complex<T> cos(const complex<T>& z) noexcept {
    const T positive=std::exp(z.imag()),negative=std::exp(-z.imag());
    const T hyperbolic_cosine=(positive+negative)/T(2),hyperbolic_sine=(positive-negative)/T(2);
    return {std::cos(z.real())*hyperbolic_cosine,-std::sin(z.real())*hyperbolic_sine};
}
template<class T> inline complex<T> tan(const complex<T>& z) noexcept { return sin(z)/cos(z); }

}
