// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <iosfwd>
#include <version>
#include <cx/native_stream_position.hpp>
#include <cx/stream_value_ops.hpp>
#include <type_traits>
#include <utility>
#include <limits>
#include <locale>
#include <system_error>

// Classic byte-stream formatting and state. No locale facets, callback
// registry or per-stream extension storage in this selection.
namespace std {
enum class io_errc {stream=1};
template<> struct is_error_code_enum<io_errc>:true_type {};
inline const error_category& iostream_category() noexcept {
    struct category final:error_category {
        const char* name()const noexcept override{return "iostream";}
        string message(int code) const override {
            return code==int(io_errc::stream)?"iostream error":"Unknown iostream error";
        }
    };
    static const category instance;
    return instance;
}
inline error_code make_error_code(io_errc e) noexcept {return error_code(int(e),iostream_category());}
inline error_condition make_error_condition(io_errc e) noexcept {return error_condition(int(e),iostream_category());}

class ios_base {
public:
    class failure:public system_error {
    public:
        explicit failure(const string& text,const error_code& code=make_error_code(io_errc::stream))
            :system_error(code,text){}
        explicit failure(const char* text,const error_code& code=make_error_code(io_errc::stream))
            :system_error(code,text){}
    };
    std::locale imbue(const std::locale&) {return std::locale::classic();}
    std::locale getloc()const noexcept {return std::locale::classic();}
    using fmtflags = unsigned;
    using iostate = unsigned;
    using openmode = unsigned;
    using seekdir = unsigned;
    static constexpr fmtflags boolalpha=1u, dec=2u, fixed=4u, hex=8u, internal=16u, left=32u,
        oct=64u, right=128u, scientific=256u, showbase=512u, showpoint=1024u,
        showpos=2048u, skipws=4096u, unitbuf=8192u, uppercase=16384u;
    static constexpr fmtflags adjustfield=left|right|internal, basefield=dec|hex|oct, floatfield=fixed|scientific;
    static constexpr iostate goodbit=0, badbit=1, eofbit=2, failbit=4;
    static constexpr openmode app=1u, ate=2u, binary=4u, in=8u, out=16u, trunc=32u, noreplace=64u;
    static constexpr seekdir beg=0, cur=1, end=2;
private:
    fmtflags flags_=skipws|dec;
    streamsize precision_=6, width_=0;
protected:
    ios_base()=default;
    void move_format(ios_base& other) noexcept {
        flags_=other.flags_;precision_=other.precision_;width_=other.width_;
    }
    void swap_format(ios_base& other) noexcept {
        ::cx::detail::streams::swap_value(flags_,other.flags_);::cx::detail::streams::swap_value(precision_,other.precision_);::cx::detail::streams::swap_value(width_,other.width_);
    }
public:
    ios_base(const ios_base&)=delete;
    ios_base& operator=(const ios_base&)=delete;
    virtual ~ios_base()=default;
    fmtflags flags() const noexcept { return flags_; }
    fmtflags flags(fmtflags value) noexcept { return ::cx::detail::streams::replace_value(flags_,value); }
    fmtflags setf(fmtflags value) noexcept { auto old=flags_; flags_|=value; return old; }
    fmtflags setf(fmtflags value,fmtflags mask) noexcept { auto old=flags_; flags_=(flags_&~mask)|(value&mask); return old; }
    void unsetf(fmtflags mask) noexcept { flags_&=~mask; }
    streamsize precision() const noexcept { return precision_; }
    streamsize precision(streamsize value) noexcept { return ::cx::detail::streams::replace_value(precision_,value); }
    streamsize width() const noexcept { return width_; }
    streamsize width(streamsize value) noexcept { return ::cx::detail::streams::replace_value(width_,value); }
};

template<class C,class Traits> class basic_ios : public ios_base {
    static_assert(is_same<C,char>::value && is_same<Traits,char_traits<char>>::value,
                  "selected Native streams require byte characters with standard traits");
    basic_streambuf<C,Traits>* buffer_=nullptr;
    basic_ostream<C,Traits>* tied_=nullptr;
    iostate state_=badbit, exceptions_=goodbit;
    C fill_=C(' ');
protected:
    // A guarded operation can throw from the buffer or from clear().
    // Preserve a masked failure already recorded by clear(). Otherwise
    // record the buffer error without replacing its original exception.
    bool record_exception(iostate error) noexcept {
        if(!(state_&exceptions_))state_|=error;
        return (state_&exceptions_)!=0;
    }
    basic_ios()=default;
    void init(basic_streambuf<C,Traits>* buffer) {
        buffer_=buffer; state_=buffer?goodbit:badbit; tied_=nullptr; exceptions_=goodbit; fill_=widen(' ');
    }
    void set_rdbuf(basic_streambuf<C,Traits>* buffer) noexcept { buffer_=buffer; }
    void move(basic_ios& other) noexcept {
        move_format(other); state_=other.state_; exceptions_=other.exceptions_; fill_=other.fill_;
        tied_=::cx::detail::streams::replace_value(other.tied_,nullptr);
    }
    void swap(basic_ios& other) noexcept {
        swap_format(other); ::cx::detail::streams::swap_value(state_,other.state_);
        ::cx::detail::streams::swap_value(exceptions_,other.exceptions_);
        ::cx::detail::streams::swap_value(fill_,other.fill_); ::cx::detail::streams::swap_value(tied_,other.tied_);
    }
public:
    using char_type=C; using traits_type=Traits; using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type; using off_type=typename Traits::off_type;
    explicit basic_ios(basic_streambuf<C,Traits>* buffer) { init(buffer); }
    basic_ios(const basic_ios&)=delete; basic_ios& operator=(const basic_ios&)=delete;
    ~basic_ios() override=default;
    explicit operator bool() const noexcept { return !fail(); }
    bool operator!() const noexcept { return fail(); }
    bool good() const noexcept { return state_==goodbit; }
    bool eof() const noexcept { return (state_&eofbit)!=0; }
    bool fail() const noexcept { return (state_&(failbit|badbit))!=0; }
    bool bad() const noexcept { return (state_&badbit)!=0; }
    iostate rdstate() const noexcept { return state_; }
    void clear(iostate state=goodbit) {
        state_=state|(buffer_?goodbit:badbit);
        if(state_&exceptions_){
#if defined(__cpp_exceptions)
            throw ios_base::failure("stream state error");
#else
            __builtin_trap();
#endif
        }
    }
    void setstate(iostate state) { clear(state_|state); }
    iostate exceptions() const noexcept { return exceptions_; }
    void exceptions(iostate mask) { exceptions_=mask; clear(state_); }
    basic_streambuf<C,Traits>* rdbuf() const noexcept { return buffer_; }
    basic_streambuf<C,Traits>* rdbuf(basic_streambuf<C,Traits>* buffer) { auto* old=buffer_; buffer_=buffer; clear(); return old; }
    basic_ostream<C,Traits>* tie() const noexcept { return tied_; }
    basic_ostream<C,Traits>* tie(basic_ostream<C,Traits>* stream) noexcept { return ::cx::detail::streams::replace_value(tied_,stream); }
    C fill() const noexcept { return fill_; }
    C fill(C character) noexcept { return ::cx::detail::streams::replace_value(fill_,character); }
    std::locale imbue(const std::locale& selection) {
        const auto previous=ios_base::imbue(selection);
        if(buffer_)buffer_->pubimbue(selection);
        return previous;
    }
    C widen(char character)const noexcept{return character;}
    char narrow(C character,char)const noexcept{return character;}
};
#define CX_STREAM_FLAG(NAME,FLAG,SET) inline ios_base& NAME(ios_base& stream){stream.SET(ios_base::FLAG);return stream;}
CX_STREAM_FLAG(boolalpha,boolalpha,setf) CX_STREAM_FLAG(noboolalpha,boolalpha,unsetf)
CX_STREAM_FLAG(showbase,showbase,setf) CX_STREAM_FLAG(noshowbase,showbase,unsetf)
CX_STREAM_FLAG(showpoint,showpoint,setf) CX_STREAM_FLAG(noshowpoint,showpoint,unsetf)
CX_STREAM_FLAG(showpos,showpos,setf) CX_STREAM_FLAG(noshowpos,showpos,unsetf)
CX_STREAM_FLAG(skipws,skipws,setf) CX_STREAM_FLAG(noskipws,skipws,unsetf)
CX_STREAM_FLAG(unitbuf,unitbuf,setf) CX_STREAM_FLAG(nounitbuf,unitbuf,unsetf)
CX_STREAM_FLAG(uppercase,uppercase,setf) CX_STREAM_FLAG(nouppercase,uppercase,unsetf)
#undef CX_STREAM_FLAG
inline ios_base& dec(ios_base& s){s.setf(ios_base::dec,ios_base::basefield);return s;}
inline ios_base& hex(ios_base& s){s.setf(ios_base::hex,ios_base::basefield);return s;}
inline ios_base& oct(ios_base& s){s.setf(ios_base::oct,ios_base::basefield);return s;}
inline ios_base& left(ios_base& s){s.setf(ios_base::left,ios_base::adjustfield);return s;}
inline ios_base& right(ios_base& s){s.setf(ios_base::right,ios_base::adjustfield);return s;}
inline ios_base& internal(ios_base& s){s.setf(ios_base::internal,ios_base::adjustfield);return s;}
inline ios_base& fixed(ios_base& s){s.setf(ios_base::fixed,ios_base::floatfield);return s;}
inline ios_base& scientific(ios_base& s){s.setf(ios_base::scientific,ios_base::floatfield);return s;}
inline ios_base& hexfloat(ios_base& s){s.setf(ios_base::floatfield,ios_base::floatfield);return s;}
inline ios_base& defaultfloat(ios_base& s){s.unsetf(ios_base::floatfield);return s;}
}
