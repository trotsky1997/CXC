#pragma once
#pragma GCC system_header
#include <bits/ranges_util.h>
#include <bits/invoke.h>
#include <bits/uniform_int_dist.h>

namespace std::ranges {
namespace __cxc_random {
template<class _R>
constexpr borrowed_iterator_t<_R> __last(_R& __r) {
    if constexpr (!borrowed_range<_R>)
        return {};
    else if constexpr (common_range<_R>)
        return ranges::end(__r);
    else
        return ranges::next(ranges::begin(__r),ranges::end(__r));
}

struct __generate_random_fn {
    template<class _R, class _G>
    requires output_range<_R, invoke_result_t<_G&>> &&
             uniform_random_bit_generator<remove_cvref_t<_G>>
    constexpr borrowed_iterator_t<_R> operator()(_R&& __r, _G&& __g) const {
        if constexpr (requires { __g.generate_random(std::forward<_R>(__r)); }) {
            __g.generate_random(std::forward<_R>(__r));
            return __last<_R>(__r);
        } else {
            auto __it = ranges::begin(__r);
            auto __end = ranges::end(__r);
            for (;__it != __end;++__it)
                *__it = __g();
            if constexpr (borrowed_range<_R>)
                return __it;
            else
                return {};
        }
    }

    template<class _G, output_iterator<invoke_result_t<_G&>> _O, sentinel_for<_O> _S>
    requires uniform_random_bit_generator<remove_cvref_t<_G>>
    constexpr _O operator()(_O __first, _S __last_it, _G&& __g) const {
        return (*this)(subrange<_O, _S>(std::move(__first), __last_it), __g);
    }

    template<class _R, class _G, class _D>
    requires output_range<_R, invoke_result_t<_D&, _G&>> && invocable<_D&, _G&> &&
             uniform_random_bit_generator<remove_cvref_t<_G>> &&
             is_arithmetic_v<invoke_result_t<_D&, _G&>>
    constexpr borrowed_iterator_t<_R> operator()(_R&& __r, _G&& __g, _D&& __d) const {
        if constexpr (requires { __d.generate_random(std::forward<_R>(__r), __g); }) {
            __d.generate_random(std::forward<_R>(__r), __g);
            return __last<_R>(__r);
        } else {
            auto __it = ranges::begin(__r);
            auto __end = ranges::end(__r);
            for (;__it != __end;++__it)
                *__it = std::__invoke(__d, __g);
            if constexpr (borrowed_range<_R>)
                return __it;
            else
                return {};
        }
    }

    template<class _G, class _D, output_iterator<invoke_result_t<_D&, _G&>> _O,
             sentinel_for<_O> _S>
    requires invocable<_D&, _G&> && uniform_random_bit_generator<remove_cvref_t<_G>> &&
             is_arithmetic_v<invoke_result_t<_D&, _G&>>
    constexpr _O operator()(_O __first, _S __last_it, _G&& __g, _D&& __d) const {
        return (*this)(subrange<_O, _S>(std::move(__first), __last_it), __g, __d);
    }
};
}
inline constexpr __cxc_random::__generate_random_fn generate_random{};
}
