// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_platform_linux.hpp>
#include <cx/calendar_civil.hpp>
#include <limits>
#include <ratio>
#include <type_traits>

// Selected Linux x86-64 arithmetic durations, clock points and civil dates.
// No timezone database, stream formatting or additional clock source.
namespace std::chrono {
template<class Rep, class Period = ratio<1>> class duration;
template<class Clock, class Duration = typename Clock::duration> class time_point;

namespace detail {
template<class T> struct is_duration : false_type {};
template<class R, class P> struct is_duration<duration<R,P>> : true_type {};

template<class A, class B>
using common_rep = decltype(false ? A{} : B{});

// A common clock tick must exactly divide both normalized periods.
template<class A, class B> struct common_period {
    static constexpr intmax_t numerator = cx::ratio_detail::gcd(A::num, B::num);
    static constexpr intmax_t divisor = cx::ratio_detail::gcd(A::den, B::den);
    using type = ratio<numerator, (A::den / divisor) * B::den>;
};

template<class To, class From, class Scale>
constexpr To convert(From value) {
    using Wide = common_rep<common_rep<To, From>, intmax_t>;
    Wide result = static_cast<Wide>(value);
    if constexpr (Scale::num != 1) result *= static_cast<Wide>(Scale::num);
    if constexpr (Scale::den != 1) result /= static_cast<Wide>(Scale::den);
    return static_cast<To>(result);
}
}

template<class Rep, class Period> class duration {
    static_assert(is_arithmetic<Rep>::value && !is_same<Rep,bool>::value,
                  "selected duration requires an arithmetic tick representation");
    static_assert(__is_ratio<Period>::value && Period::num > 0, "duration requires a positive ratio");
    Rep ticks_;
public:
    using rep = Rep;
    using period = typename Period::type;
    constexpr duration() = default;
    template<class R>
    requires (is_arithmetic<R>::value && (is_floating_point<rep>::value || !is_floating_point<R>::value))
    constexpr explicit duration(const R& count) : ticks_(static_cast<rep>(count)) {}
    template<class R, class P>
    requires (is_floating_point<rep>::value ||
              (!is_floating_point<R>::value && ratio_divide<P,period>::den == 1))
    constexpr duration(const duration<R,P>& other)
        : ticks_(detail::convert<rep,R,ratio_divide<P,period>>(other.count())) {}

    constexpr rep count() const { return ticks_; }
    static constexpr duration zero() noexcept { return duration(rep(0)); }
    static constexpr duration min() noexcept { return duration(numeric_limits<rep>::lowest()); }
    static constexpr duration max() noexcept { return duration(numeric_limits<rep>::max()); }
    constexpr duration operator+() const { return *this; }
    constexpr duration operator-() const { return duration(-ticks_); }
    constexpr duration& operator++() { ++ticks_; return *this; }
    constexpr duration operator++(int) { auto old = *this; ++*this; return old; }
    constexpr duration& operator--() { --ticks_; return *this; }
    constexpr duration operator--(int) { auto old = *this; --*this; return old; }
    constexpr duration& operator+=(const duration& v) { ticks_ += v.count(); return *this; }
    constexpr duration& operator-=(const duration& v) { ticks_ -= v.count(); return *this; }
    constexpr duration& operator*=(const rep& v) { ticks_ *= v; return *this; }
    constexpr duration& operator/=(const rep& v) { ticks_ /= v; return *this; }
};
using nanoseconds = duration<long,nano>;
using microseconds = duration<long,micro>;
using milliseconds = duration<long,milli>;
using seconds = duration<long>;
using minutes = duration<long,ratio<60>>;
using hours = duration<long,ratio<3600>>;
using days = duration<long,ratio<86400>>;

template<class To, class R, class P>
requires (detail::is_duration<To>::value)
constexpr To duration_cast(const duration<R,P>& from) {
    using Scale = ratio_divide<P,typename To::period>;
    return To(detail::convert<typename To::rep,R,Scale>(from.count()));
}
}

namespace std {
template<class R, class P, class S, class Q>
struct common_type<chrono::duration<R,P>,chrono::duration<S,Q>> {
    using type = chrono::duration<chrono::detail::common_rep<R,S>,typename chrono::detail::common_period<P,Q>::type>;
};
template<class C, class D, class E>
struct common_type<chrono::time_point<C,D>,chrono::time_point<C,E>> {
    using type = chrono::time_point<C,typename common_type<D,E>::type>;
};
}

namespace std::chrono {
#define CX_CHRONO_DURATION_OP(op) \
template<class R, class P, class S, class Q> \
constexpr auto operator op(const duration<R,P>& a, const duration<S,Q>& b) { \
    using D = typename common_type<duration<R,P>,duration<S,Q>>::type; \
    return D(a).count() op D(b).count(); \
}
CX_CHRONO_DURATION_OP(==)
CX_CHRONO_DURATION_OP(!=)
CX_CHRONO_DURATION_OP(<)
CX_CHRONO_DURATION_OP(>)
CX_CHRONO_DURATION_OP(<=)
CX_CHRONO_DURATION_OP(>=)
CX_CHRONO_DURATION_OP(/)
#undef CX_CHRONO_DURATION_OP

template<class R, class P, class S, class Q>
constexpr auto operator+(const duration<R,P>& a, const duration<S,Q>& b) {
    using D = typename common_type<duration<R,P>,duration<S,Q>>::type;
    return D(D(a).count() + D(b).count());
}
template<class R, class P, class S, class Q>
constexpr auto operator-(const duration<R,P>& a, const duration<S,Q>& b) {
    using D = typename common_type<duration<R,P>,duration<S,Q>>::type;
    return D(D(a).count() - D(b).count());
}
template<class R, class P, class S> requires (is_arithmetic<S>::value)
constexpr auto operator*(const duration<R,P>& value, const S& scalar) {
    return duration<detail::common_rep<R,S>,P>(value.count() * scalar);
}
template<class R, class P, class S> requires (is_arithmetic<S>::value)
constexpr auto operator*(const S& scalar, const duration<R,P>& value) { return value * scalar; }
template<class R, class P, class S> requires (is_arithmetic<S>::value)
constexpr auto operator/(const duration<R,P>& value, const S& scalar) {
    return duration<detail::common_rep<R,S>,P>(value.count() / scalar);
}

template<class To, class R, class P>
requires (detail::is_duration<To>::value)
constexpr To floor(const duration<R,P>& value) {
    To result = duration_cast<To>(value);
    if (result > value) result -= To(1);
    return result;
}
template<class To, class R, class P>
requires (detail::is_duration<To>::value)
constexpr To ceil(const duration<R,P>& value) {
    To result = duration_cast<To>(value);
    if (result < value) result += To(1);
    return result;
}

template<class Clock, class Duration> class time_point {
    static_assert(detail::is_duration<Duration>::value, "time_point requires a duration");
public:
    using clock = Clock;
    using duration = Duration;
    using rep = typename duration::rep;
    using period = typename duration::period;
    constexpr time_point() : elapsed_(duration::zero()) {}
    constexpr explicit time_point(const duration& elapsed) : elapsed_(elapsed) {}
    template<class D> requires (__is_convertible(D,duration))
    constexpr time_point(const time_point<Clock,D>& t) : elapsed_(t.time_since_epoch()) {}
    constexpr duration time_since_epoch() const { return elapsed_; }
    static constexpr time_point min() noexcept { return time_point(duration::min()); }
    static constexpr time_point max() noexcept { return time_point(duration::max()); }
    constexpr time_point& operator+=(const duration& d) { elapsed_ += d; return *this; }
    constexpr time_point& operator-=(const duration& d) { elapsed_ -= d; return *this; }
private:
    duration elapsed_;
};

#define CX_CHRONO_POINT_OP(op) \
template<class C, class D, class E> \
constexpr auto operator op(const time_point<C,D>& a, const time_point<C,E>& b) { \
    return a.time_since_epoch() op b.time_since_epoch(); \
}
CX_CHRONO_POINT_OP(==)
CX_CHRONO_POINT_OP(!=)
CX_CHRONO_POINT_OP(<)
CX_CHRONO_POINT_OP(>)
CX_CHRONO_POINT_OP(<=)
CX_CHRONO_POINT_OP(>=)
CX_CHRONO_POINT_OP(-)
#undef CX_CHRONO_POINT_OP
template<class C, class D, class R, class P>
constexpr auto operator+(const time_point<C,D>& t, const duration<R,P>& delta) {
    using Result = time_point<C,typename common_type<D,duration<R,P>>::type>;
    return Result(t.time_since_epoch() + delta);
}
template<class C, class D, class R, class P>
constexpr auto operator+(const duration<R,P>& delta, const time_point<C,D>& t) { return t + delta; }
template<class C, class D, class R, class P>
constexpr auto operator-(const time_point<C,D>& t, const duration<R,P>& delta) {
    using Result = time_point<C,typename common_type<D,duration<R,P>>::type>;
    return Result(t.time_since_epoch() - delta);
}
template<class To, class C, class D>
constexpr time_point<C,To> time_point_cast(const time_point<C,D>& t) {
    return time_point<C,To>(duration_cast<To>(t.time_since_epoch()));
}
template<class To, class C, class D>
constexpr time_point<C,To> floor(const time_point<C,D>& t) {
    return time_point<C,To>(floor<To>(t.time_since_epoch()));
}
template<class To, class C, class D>
constexpr time_point<C,To> ceil(const time_point<C,D>& t) {
    return time_point<C,To>(ceil<To>(t.time_since_epoch()));
}

// Match the standalone runtime's checked Linux clock policy. now() has no
// error channel, so never substitute an epoch or wrap an unrepresentable
// deadline. The underlying counted reads are also available to callers.
struct steady_clock {
    using duration = nanoseconds;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = chrono::time_point<steady_clock,duration>;
    static constexpr bool is_steady = true;
    static time_point now() noexcept {
        unsigned long long ticks;
        if (!cx::native::read_monotonic_ns(ticks) ||
            ticks > static_cast<unsigned long long>(numeric_limits<rep>::max())) __builtin_trap();
        return time_point(duration(static_cast<rep>(ticks)));
    }
};
struct system_clock {
    using duration = nanoseconds;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = chrono::time_point<system_clock,duration>;
    static constexpr bool is_steady = false;
    static time_point now() noexcept {
        unsigned long long ticks;
        if (!cx::native::read_realtime_ns(ticks) ||
            ticks > static_cast<unsigned long long>(numeric_limits<rep>::max())) __builtin_trap();
        return time_point(duration(static_cast<rep>(ticks)));
    }
};
using high_resolution_clock = system_clock;
template<class D> using sys_time = time_point<system_clock,D>;
using sys_seconds = sys_time<seconds>;
using sys_days = sys_time<days>;

// Civil dates share the platform's proleptic Gregorian calendar. A
// month/day pair can represent an invalid input until ok() is queried.
class year {
    int value_;
public:
    year() = default;
    constexpr explicit year(int y) noexcept : value_(y) {}
    constexpr explicit operator int() const noexcept { return value_; }
    constexpr bool ok() const noexcept { return value_ >= -32767 && value_ <= 32767; }
    constexpr bool is_leap() const noexcept { return cxc_native_calendar::leap(value_); }
    static constexpr year min() noexcept { return year(-32767); }
    static constexpr year max() noexcept { return year(32767); }
    friend constexpr bool operator==(year,year) noexcept = default;
};
class month {
    unsigned value_;
public:
    month() = default;
    constexpr explicit month(unsigned m) noexcept : value_(m) {}
    constexpr explicit operator unsigned() const noexcept { return value_; }
    constexpr bool ok() const noexcept { return value_ >= 1 && value_ <= 12; }
    friend constexpr bool operator==(month,month) noexcept = default;
};
class day {
    unsigned value_;
public:
    day() = default;
    constexpr explicit day(unsigned d) noexcept : value_(d) {}
    constexpr explicit operator unsigned() const noexcept { return value_; }
    constexpr bool ok() const noexcept { return value_ >= 1 && value_ <= 31; }
    friend constexpr bool operator==(day,day) noexcept = default;
};
class year_month {
    chrono::year y_;
    chrono::month m_;
public:
    year_month() = default;
    constexpr year_month(chrono::year y,chrono::month m) noexcept : y_(y),m_(m) {}
    constexpr chrono::year year() const noexcept { return y_; }
    constexpr chrono::month month() const noexcept { return m_; }
    constexpr bool ok() const noexcept { return y_.ok() && m_.ok(); }
    friend constexpr bool operator==(year_month,year_month) noexcept = default;
};
class year_month_day {
    chrono::year y_;
    chrono::month m_;
    chrono::day d_;
public:
    year_month_day() = default;
    constexpr year_month_day(chrono::year y,chrono::month m,chrono::day d) noexcept
        : y_(y),m_(m),d_(d) {}
    constexpr year_month_day(const sys_days& date) noexcept
        : y_(-32768),m_(0),d_(0) {
        const auto index=date.time_since_epoch().count();
        if(index<cxc_native_calendar::days_from_civil(-32767,1,1) ||
           index>cxc_native_calendar::days_from_civil(32767,12,31)) return;
        int y=0,m=0,d=0;
        cxc_native_calendar::civil_from_days(index,y,m,d);
        y_=chrono::year(y);
        m_=chrono::month(static_cast<unsigned>(m));
        d_=chrono::day(static_cast<unsigned>(d));
    }
    constexpr chrono::year year() const noexcept { return y_; }
    constexpr chrono::month month() const noexcept { return m_; }
    constexpr chrono::day day() const noexcept { return d_; }
    constexpr bool ok() const noexcept {
        if(!y_.ok() || !m_.ok() || !d_.ok())return false;
        return static_cast<unsigned>(d_) <= static_cast<unsigned>(
            cxc_native_calendar::month_length(static_cast<int>(y_),static_cast<unsigned>(m_)));
    }
    constexpr operator sys_days() const noexcept {
        if(!y_.ok() || !m_.ok())__builtin_trap();
        const auto first=cxc_native_calendar::days_from_civil(
            static_cast<int>(y_),static_cast<unsigned>(m_),1);
        return sys_days(days(first+static_cast<unsigned>(d_)-1));
    }
    friend constexpr bool operator==(year_month_day,year_month_day) noexcept = default;
};
constexpr year_month operator/(year y,month m) noexcept {return year_month(y,m);}
constexpr year_month operator/(year y,int m) noexcept {return y/month(static_cast<unsigned>(m));}
constexpr year_month_day operator/(year_month ym,day d) noexcept {return {ym.year(),ym.month(),d};}
constexpr year_month_day operator/(year_month ym,int d) noexcept {return ym/day(static_cast<unsigned>(d));}
}

namespace std::chrono::detail {
template<class D>
constexpr D literal_ticks(unsigned long long ticks) {
    if (ticks > static_cast<unsigned long long>(numeric_limits<typename D::rep>::max()))
        __builtin_trap();
    return D(static_cast<typename D::rep>(ticks));
}
}

namespace std {
inline namespace literals {
inline namespace chrono_literals {
constexpr chrono::hours operator""h(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::hours>(n);
}
constexpr chrono::duration<long double,ratio<3600>> operator""h(long double n) {
    return chrono::duration<long double,ratio<3600>>(n);
}
constexpr chrono::minutes operator""min(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::minutes>(n);
}
constexpr chrono::duration<long double,ratio<60>> operator""min(long double n) {
    return chrono::duration<long double,ratio<60>>(n);
}
constexpr chrono::seconds operator""s(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::seconds>(n);
}
constexpr chrono::duration<long double> operator""s(long double n) {
    return chrono::duration<long double>(n);
}
constexpr chrono::milliseconds operator""ms(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::milliseconds>(n);
}
constexpr chrono::duration<long double,milli> operator""ms(long double n) {
    return chrono::duration<long double,milli>(n);
}
constexpr chrono::microseconds operator""us(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::microseconds>(n);
}
constexpr chrono::duration<long double,micro> operator""us(long double n) {
    return chrono::duration<long double,micro>(n);
}
constexpr chrono::nanoseconds operator""ns(unsigned long long n) {
    return chrono::detail::literal_ticks<chrono::nanoseconds>(n);
}
constexpr chrono::duration<long double,nano> operator""ns(long double n) {
    return chrono::duration<long double,nano>(n);
}
}
}
namespace chrono { using namespace literals::chrono_literals; }
}
