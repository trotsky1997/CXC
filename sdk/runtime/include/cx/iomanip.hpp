// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_IOMANIP
#include <istream>
#include <memory>
#else
#include "istream.hpp"
#endif
namespace std {
struct __cx_width {int value;};struct __cx_precision {int value;};struct __cx_base {int value;};
struct __cx_setflags {ios_base::fmtflags value;};struct __cx_resetflags {ios_base::fmtflags value;};
template<class C>struct __cx_fill {C value;};
inline __cx_width setw(int value){return {value};}
inline __cx_precision setprecision(int value){return {value};}
inline __cx_base setbase(int value){return {value};}
inline __cx_setflags setiosflags(ios_base::fmtflags value){return {value};}
inline __cx_resetflags resetiosflags(ios_base::fmtflags value){return {value};}
template<class C>__cx_fill<C> setfill(C value){return {value};}
inline void __cx_apply(ios_base& stream,__cx_width setting){stream.width(setting.value);}
inline void __cx_apply(ios_base& stream,__cx_precision setting){stream.precision(setting.value);}
inline void __cx_apply(ios_base& stream,__cx_base setting){stream.setf(setting.value==8?ios_base::oct:setting.value==10?ios_base::dec:setting.value==16?ios_base::hex:0,ios_base::basefield);}
inline void __cx_apply(ios_base& stream,__cx_setflags setting){stream.setf(setting.value);}
inline void __cx_apply(ios_base& stream,__cx_resetflags setting){stream.unsetf(setting.value);}
template<class C,class Traits,class Setting>
    requires(is_same_v<Setting,__cx_width>||is_same_v<Setting,__cx_precision>||is_same_v<Setting,__cx_base>||is_same_v<Setting,__cx_setflags>||is_same_v<Setting,__cx_resetflags>)
basic_ostream<C,Traits>& operator<<(basic_ostream<C,Traits>& stream,Setting setting){__cx_apply(stream,setting);return stream;}
template<class C,class Traits,class Setting>
    requires(is_same_v<Setting,__cx_width>||is_same_v<Setting,__cx_precision>||is_same_v<Setting,__cx_base>||is_same_v<Setting,__cx_setflags>||is_same_v<Setting,__cx_resetflags>)
basic_istream<C,Traits>& operator>>(basic_istream<C,Traits>& stream,Setting setting){__cx_apply(stream,setting);return stream;}
template<class C,class Traits>basic_ostream<C,Traits>& operator<<(basic_ostream<C,Traits>& stream,__cx_fill<C> setting){stream.fill(setting.value);return stream;}
template<class C,class Traits>basic_istream<C,Traits>& operator>>(basic_istream<C,Traits>& stream,__cx_fill<C> setting){stream.fill(setting.value);return stream;}
}
#include "quoted.hpp"
