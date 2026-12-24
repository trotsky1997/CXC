// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <type_traits>

namespace std {
namespace __cx_random_detail {

template<class T>
using unsigned_t = typename make_unsigned<T>::type;

// Extract unbiased binary digits from any standard integral URBG. For a
// non-power-of-two engine range, discard the incomplete upper tail first.
template<class U,class G>
U bits(G& g, unsigned count) {
    using R = typename G::result_type;
    using E = unsigned_t<R>;
    static_assert(is_unsigned_v<U>);
    constexpr unsigned digits = numeric_limits<E>::digits;
    if(count>numeric_limits<U>::digits)std::terminate();
    const E lo = static_cast<E>(G::min());
    const E hi = static_cast<E>(G::max());
    const E span = static_cast<E>(hi - lo + E(1)); // zero denotes full domain
    unsigned available;
    if (span == 0) available = digits;
    else {
        available = 0;
        for (E x = span; x > E(1); x >>= 1) ++available;
    }
    if (available == 0)std::terminate();
    U out = 0;
    unsigned made = 0;
    while (made < count) {
        E x;
        if (span == 0) x = static_cast<E>(g()) - lo;
        else {
            const E limit = E(1) << available;
            do { x = static_cast<E>(g()) - lo; } while (x >= limit);
        }
        const unsigned take = (count - made < available) ? count - made : available;
        if (take < digits) x &= (E(1) << take) - E(1);
        out |= static_cast<U>(static_cast<U>(x) << made);
        made += take;
    }
    return out;
}

template<class U, class G>
U below(G& g, U bound) {
    if (bound == U(0)) return bits<U>(g, numeric_limits<U>::digits);
    unsigned width = 0;
    for (U x = bound - U(1); x != U(0); x >>= 1) ++width;
    if (width == 0) return U(0);
    U x;
    do { x = bits<U>(g, width); } while (x >= bound);
    return x;
}

template<class T>
T from_unsigned(unsigned_t<T> x) { return static_cast<T>(x); }

template<class Real,class G>Real unit(G& g){
    constexpr unsigned count=numeric_limits<Real>::digits;
    static_assert(count<=numeric_limits<uint64_t>::digits);
    const auto value=bits<uint64_t>(g,count);
    Real denominator=1;for(unsigned i=0;i<count;++i)denominator*=Real(2);
    return static_cast<Real>(value)/denominator;
}

} // namespace __cx_random_detail

template<class IntType = int>
class uniform_int_distribution {
    static_assert(is_integral<IntType>::value && !is_same<IntType, bool>::value,
                  "uniform_int_distribution requires a non-bool integral type");
public:
    using result_type = IntType;
    class param_type {
    public:
        using distribution_type = uniform_int_distribution;
        explicit param_type(IntType a = 0, IntType b = numeric_limits<IntType>::max()) : a_(a), b_(b) {}
        IntType a() const { return a_; }
        IntType b() const { return b_; }
        friend bool operator==(const param_type&, const param_type&) = default;
    private: IntType a_, b_;
    };
    explicit uniform_int_distribution(IntType a = 0, IntType b = numeric_limits<IntType>::max()) : p_(a,b) {}
    explicit uniform_int_distribution(const param_type& p) : p_(p) {}
    void reset() {}
    IntType a() const { return p_.a(); }
    IntType b() const { return p_.b(); }
    param_type param() const { return p_; }
    void param(const param_type& p) { p_ = p; }
    IntType min() const { return p_.a(); }
    IntType max() const { return p_.b(); }
    template<class G> IntType operator()(G& g) { return (*this)(g, p_); }
    template<class G> IntType operator()(G& g, const param_type& p) {
        using U = __cx_random_detail::unsigned_t<IntType>;
        const U a = static_cast<U>(p.a()), b = static_cast<U>(p.b());
        const U width = static_cast<U>(b - a + U(1));
        return static_cast<IntType>(a + __cx_random_detail::below<U>(g, width));
    }
    friend bool operator==(const uniform_int_distribution&, const uniform_int_distribution&) = default;
private: param_type p_;
};

template<class RealType = double>
class uniform_real_distribution {
    static_assert(is_same_v<RealType,float>||is_same_v<RealType,double>, "self uniform_real_distribution supports float/double");
public:
    using result_type = RealType;
    class param_type {
    public:
        using distribution_type = uniform_real_distribution;
        explicit param_type(RealType a = 0, RealType b = 1) : a_(a), b_(b) {}
        RealType a() const { return a_; } RealType b() const { return b_; }
        friend bool operator==(const param_type&, const param_type&) = default;
    private: RealType a_, b_;
    };
    explicit uniform_real_distribution(RealType a = 0, RealType b = 1) : p_(a,b) {}
    explicit uniform_real_distribution(const param_type& p) : p_(p) {}
    void reset() {}
    RealType a() const { return p_.a(); } RealType b() const { return p_.b(); }
    param_type param() const { return p_; } void param(const param_type& p) { p_ = p; }
    RealType min() const { return p_.a(); } RealType max() const { return p_.b(); }
    template<class G> RealType operator()(G& g) { return (*this)(g,p_); }
    template<class G> RealType operator()(G& g, const param_type& p) {
        const RealType unit=__cx_random_detail::unit<RealType>(g);
        RealType r = p.a()<RealType(0)&&p.b()>RealType(0)
            ?p.a()*(RealType(1)-unit)+p.b()*unit:p.a()+(p.b()-p.a())*unit;
        return r < p.b() ? r : nextafter(p.b(), p.a());
    }
    friend bool operator==(const uniform_real_distribution&, const uniform_real_distribution&) = default;
private: param_type p_;
};

class bernoulli_distribution {
public:
    using result_type = bool;
    class param_type {
    public:
        using distribution_type = bernoulli_distribution;
        explicit param_type(double p = 0.5) : p_(p) {}
        double p() const { return p_; }
        friend bool operator==(const param_type&, const param_type&) = default;
    private: double p_;
    };
    explicit bernoulli_distribution(double p = 0.5) : p_(p) {}
    explicit bernoulli_distribution(const param_type& p) : p_(p) {}
    void reset() {} double p() const { return p_.p(); }
    param_type param() const { return p_; } void param(const param_type& p) { p_ = p; }
    result_type min() const { return false; } result_type max() const { return true; }
    template<class G> result_type operator()(G& g) { return (*this)(g,p_); }
    template<class G> result_type operator()(G& g, const param_type& p) {
        if (!(p.p() > 0.0)) return false;
        if (p.p() >= 1.0) return true;
        const double u = __cx_random_detail::unit<double>(g);
        return u < p.p();
    }
    friend bool operator==(const bernoulli_distribution&, const bernoulli_distribution&) = default;
private: param_type p_;
};

// Marsaglia polar normal sampler. Inputs are clamped to finite safe values;
// non-finite mean becomes zero and non-finite or negative standard deviation
// becomes zero. A zero deviation returns the mean without drawing from the URBG.
template<class RealType = double>
class normal_distribution {
    static_assert(is_same_v<RealType,float>||is_same_v<RealType,double>, "self normal_distribution supports float/double");
public:
    using result_type = RealType;
    class param_type {
    public:
        using distribution_type = normal_distribution;
        explicit param_type(RealType mean = 0, RealType stddev = 1) : mean_(mean), stddev_(stddev) {}
        RealType mean() const { return mean_; } RealType stddev() const { return stddev_; }
        friend bool operator==(const param_type&, const param_type&) = default;
    private: RealType mean_, stddev_;
    };
    explicit normal_distribution(RealType mean = 0, RealType stddev = 1) : p_(mean,stddev) {}
    explicit normal_distribution(const param_type& p) : p_(p) {}
    void reset() { saved_ = false; }
    RealType mean() const { return p_.mean(); } RealType stddev() const { return p_.stddev(); }
    param_type param() const { return p_; } void param(const param_type& p) { p_ = p; reset(); }
    RealType min() const { return -numeric_limits<RealType>::infinity(); }
    RealType max() const { return numeric_limits<RealType>::infinity(); }
    template<class G> RealType operator()(G& g) { return (*this)(g,p_); }
    template<class G> RealType operator()(G& g, const param_type& p) {
        const RealType mean = isfinite(p.mean()) ? p.mean() : RealType(0);
        const RealType sd = isfinite(p.stddev()) && p.stddev() > RealType(0) ? p.stddev() : RealType(0);
        if (sd == RealType(0)) return mean;
        if (saved_) { saved_ = false; return mean + sd * saved_value_; }
        uniform_real_distribution<RealType> u(RealType(0), RealType(1));
        RealType x, y, s;
        do { x = RealType(2) * u(g) - RealType(1); y = RealType(2) * u(g) - RealType(1); s = x*x + y*y; }
        while (!(s > RealType(0) && s < RealType(1)));
        const RealType m = sqrt(RealType(-2) * log(s) / s);
        saved_value_ = y * m; saved_ = true;
        return mean + sd * x * m;
    }
    friend bool operator==(const normal_distribution& a, const normal_distribution& b) {
        return a.p_ == b.p_ && a.saved_ == b.saved_ && (!a.saved_ || a.saved_value_ == b.saved_value_);
    }
private: param_type p_; bool saved_ = false; RealType saved_value_ = 0;
};

} // namespace std
