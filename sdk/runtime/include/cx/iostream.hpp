// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_IOSTREAM
#include <istream>
#include <cx/stdio_text.hpp>
#else
#include "istream.hpp"
#include "stdio_text.hpp"
#endif
namespace cx::detail::streams {
// Borrow the self FILE resolver. No streambuf closes a standard FILE or imports
// the host FILE layout. Delayed lookup also avoids startup initialization order.
class stdio_streambuf final : public std::streambuf {
    FILE*(*file_)()noexcept;
    int cached_=EOF;
public:
    explicit stdio_streambuf(FILE*(*resolver)()noexcept):file_(resolver){}
    bool __io_failed()const noexcept override{return ::ferror(file_())!=0;}
protected:
    int_type underflow()override{if(cached_==EOF){auto* file=file_();::clearerr(file);cached_=::fgetc(file);}return cached_==EOF?traits_type::eof():traits_type::to_int_type(static_cast<char>(cached_));}
    int_type uflow()override{auto result=underflow();if(!traits_type::eq_int_type(result,traits_type::eof()))cached_=EOF;return result;}
    std::streamsize xsgetn(char* destination,std::streamsize count)override{
        std::streamsize done=0;
        if(count>0&&cached_!=EOF){destination[done++]=static_cast<char>(cached_);cached_=EOF;}
        if(done<count)done+=static_cast<std::streamsize>(::fread(destination+done,1,static_cast<std::size_t>(count-done),file_()));
        return done;
    }
    int_type overflow(int_type character=traits_type::eof())override{
        if(traits_type::eq_int_type(character,traits_type::eof()))return sync()==0?traits_type::not_eof(character):traits_type::eof();
        return ::fputc(static_cast<unsigned char>(traits_type::to_char_type(character)),file_())==EOF?traits_type::eof():character;
    }
    std::streamsize xsputn(const char* source,std::streamsize count)override{return static_cast<std::streamsize>(::fwrite(source,1,static_cast<std::size_t>(count),file_()));}
    int sync()override{return ::fflush(file_());}
};
inline stdio_streambuf standard_input(cx_stdio_stdin),standard_output(cx_stdio_stdout),standard_error(cx_stdio_stderr);
}
namespace std {
inline istream cin(&cx::detail::streams::standard_input);
inline ostream cout(&cx::detail::streams::standard_output);
inline ostream cerr(&cx::detail::streams::standard_error);
inline ostream clog(&cx::detail::streams::standard_error);
namespace __cx_streams {
struct initialize {
    initialize()noexcept{cin.tie(&cout);cerr.tie(&cout);cerr.setf(ios_base::unitbuf);}
};
inline initialize setup;
}
}
