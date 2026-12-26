// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#if __STDC_HOSTED__
#include <iostream>
#include <limits>
#else
#include <cx/native_output_api.hpp>
#endif
namespace cxc::support::byte_output {
// Explicit byte sinks, not a replacement standard stream ABI. Hosted
// maintenance uses its actual ostream. Native writes through the selected
// OutputStream, and quote() uses its own real counted string owner.
inline bool write_data(std::string& sink,const char* data,std::size_t count) {
    sink.append(data,count);return true;
}
#if __STDC_HOSTED__
inline std::ostream& stdout_sink() { return std::cout; }
inline std::ostream& stderr_sink() { return std::cerr; }
inline bool good(std::ostream& sink) { return static_cast<bool>(sink); }
inline bool write_data(std::ostream& sink,const char* data,std::size_t count) {
    const auto maximum=static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max());
    while(count) {
        const auto chunk=count>maximum?maximum:count;
        sink.write(data,static_cast<std::streamsize>(chunk));
        if(!sink)return false;
        data+=chunk;count-=chunk;
    }
    return good(sink);
}
inline bool write_number(std::ostream& sink,unsigned long long value) {
    sink<<value;return good(sink);
}
inline bool write_number(std::ostream& sink,long long value) {
    sink<<value;return good(sink);
}
inline bool flush(std::ostream& sink) {sink.flush();return good(sink);}
#else
inline cx::native::OutputStream& stdout_sink() { return cx::native::standard_output(); }
inline cx::native::OutputStream& stderr_sink() { return cx::native::standard_error(); }
inline bool good(cx::native::OutputStream& sink) { return cx::native::output_good(sink); }
inline bool write_data(cx::native::OutputStream& sink,const char* data,std::size_t count) {
    return cx::native::output_write(sink,data,count);
}
inline bool write_number(cx::native::OutputStream& sink,unsigned long long value) {
    return cx::native::output_unsigned_decimal(sink,value);
}
inline bool write_number(cx::native::OutputStream& sink,long long value) {
    return cx::native::output_signed_decimal(sink,value);
}
inline bool flush(cx::native::OutputStream& sink) {return cx::native::output_flush(sink);}
#endif

template<class Sink>
bool write_part(Sink& sink,const std::string& value) {
    return write_data(sink,value.data(),value.size());
}
template<class Sink>
bool write_part(Sink& sink,const char* value) {
    return write_data(sink,value,std::char_traits<char>::length(value));
}
template<class Sink>
bool write_part(Sink& sink,char value) { return write_data(sink,&value,1); }
template<class Sink>
bool write_part(Sink& sink,unsigned long long value) { return write_number(sink,value); }
template<class Sink> bool write_part(Sink& sink,long long value) {return write_number(sink,value);}
template<class Sink> bool write_part(Sink& sink,unsigned long value) {return write_number(sink,static_cast<unsigned long long>(value));}
template<class Sink> bool write_part(Sink& sink,long value) {return write_number(sink,static_cast<long long>(value));}
template<class Sink> bool write_part(Sink& sink,unsigned int value) {return write_number(sink,static_cast<unsigned long long>(value));}
template<class Sink> bool write_part(Sink& sink,int value) {return write_number(sink,static_cast<long long>(value));}
template<class Sink> bool write_hex_word(Sink& sink,unsigned int value) {
    static_assert(sizeof(unsigned int)==4);
    constexpr char digits[]="0123456789abcdef";
    char text[8];unsigned begin=8;
    do { text[--begin]=digits[value&15u];value>>=4; }while(value);
    return write_data(sink,text+begin,8-begin);
}
template<class Sink,class... Parts>
bool write_report(Sink& sink,const Parts&... parts) {
    return (write_part(sink,parts)&&...);
}
}
