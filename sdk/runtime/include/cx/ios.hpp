// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "iosfwd.hpp"
#include "locale.hpp"
#include "system_error.hpp"
#include <exception>
#include <limits>
#include <memory>
#include <utility>
#include <vector>
namespace std {
enum class io_errc {stream=1};
template<>struct is_error_code_enum<io_errc>:true_type {};
namespace __cx_ios {
class category final:public error_category {
public:
    const char* name()const noexcept override{return "iostream";}
    string message(int value)const override{return value==1?"iostream error":"unknown iostream error";}
};
}
inline const error_category& iostream_category()noexcept{static __cx_ios::category category;return category;}
inline error_code make_error_code(io_errc value)noexcept{return {static_cast<int>(value),iostream_category()};}
inline error_condition make_error_condition(io_errc value)noexcept{return {static_cast<int>(value),iostream_category()};}

class ios_base {
public:
    class failure:public system_error {
    public:
        explicit failure(const string& text,const error_code& code=make_error_code(io_errc::stream)):system_error(code,text){}
        explicit failure(const char* text,const error_code& code=make_error_code(io_errc::stream)):system_error(code,text){}
    };
    using fmtflags = unsigned;
    using iostate = unsigned;
    using openmode = unsigned;
    using seekdir = unsigned;
    enum event {erase_event,imbue_event,copyfmt_event};
    using event_callback=void(*)(event,ios_base&,int);
    static constexpr fmtflags boolalpha=1u, dec=2u, fixed=4u, hex=8u, internal=16u, left=32u,
        oct=64u, right=128u, scientific=256u, showbase=512u, showpoint=1024u,
        showpos=2048u, skipws=4096u, unitbuf=8192u, uppercase=16384u;
    static constexpr fmtflags adjustfield=left|right|internal, basefield=dec|hex|oct, floatfield=fixed|scientific;
    static constexpr iostate goodbit=0, badbit=1, eofbit=2, failbit=4;
    static constexpr openmode app=1u, ate=2u, binary=4u, in=8u, out=16u, trunc=32u, noreplace=64u;
    static constexpr seekdir beg=0, cur=1, end=2;
private:
    fmtflags flags_ = skipws|dec;
    streamsize precision_ = 6, width_ = 0;
    std::locale locale_;
    struct word {long integer=0;void* pointer=nullptr;};
    std::vector<word> words_;
    struct callback_node {
        event_callback function;
        int index;
        std::shared_ptr<const callback_node> previous;
    };
    std::shared_ptr<const callback_node> callbacks_;
    long failed_integer_=0;
    void* failed_pointer_=nullptr;
    word* storage(int index){
        if(index<0){storage_failure();return nullptr;}
        auto grow=[&]() -> word* {
            const auto offset=static_cast<std::size_t>(index);
            if(offset>=words_.size())words_.resize(offset+1);
            return std::addressof(words_[offset]);
        };
#if defined(__cpp_exceptions)
        try{return grow();}catch(...){storage_failure();return nullptr;}
#else
        return grow();
#endif
    }
protected:
    ios_base() = default;
    virtual void storage_failure(){
#if defined(__cpp_exceptions)
        throw failure("stream extension storage unavailable");
#else
        std::terminate();
#endif
    }
    void call_callbacks(event selected)noexcept{
        // A persistent registration chain keeps the current dispatch stable
        // when a callback registers another callback. New entries participate
        // in the next event, including a later nested event.
        auto current=callbacks_;
        while(current){
#if defined(__cpp_exceptions)
            try{current->function(selected,*this,current->index);}catch(...){}
#else
            current->function(selected,*this,current->index);
#endif
            current=current->previous;
        }
    }
    void copy_format(const ios_base& other) {
        auto copied_words=other.words_;
        flags_=other.flags_; precision_=other.precision_; width_=other.width_;locale_=other.locale_;
        words_=std::move(copied_words);callbacks_=other.callbacks_;
    }
    void move_format(ios_base& other)noexcept{
        call_callbacks(erase_event);
        flags_=other.flags_;precision_=other.precision_;width_=other.width_;locale_=other.locale_;
        words_=std::move(other.words_);other.words_.clear();callbacks_=std::move(other.callbacks_);
    }
    void swap_format(ios_base& other) noexcept {
        std::swap(flags_,other.flags_); std::swap(precision_,other.precision_); std::swap(width_,other.width_);std::swap(locale_,other.locale_);
        words_.swap(other.words_);callbacks_.swap(other.callbacks_);
    }
public:
    ios_base(const ios_base&)=delete; ios_base& operator=(const ios_base&)=delete;
    virtual ~ios_base(){call_callbacks(erase_event);}
    fmtflags flags() const noexcept { return flags_; }
    fmtflags flags(fmtflags value) noexcept { return std::exchange(flags_,value); }
    fmtflags setf(fmtflags value) noexcept { auto old=flags_; flags_|=value; return old; }
    fmtflags setf(fmtflags value,fmtflags mask) noexcept { auto old=flags_; flags_=(flags_&~mask)|(value&mask); return old; }
    void unsetf(fmtflags mask) noexcept { flags_&=~mask; }
    streamsize precision() const noexcept { return precision_; }
    streamsize precision(streamsize value) noexcept { return std::exchange(precision_,value); }
    streamsize width() const noexcept { return width_; }
    streamsize width(streamsize value) noexcept { return std::exchange(width_,value); }
    std::locale getloc()const noexcept{return locale_;}
    std::locale imbue(const std::locale& value){auto old=locale_;locale_=value;call_callbacks(imbue_event);return old;}
    static int xalloc()noexcept{
        static unsigned next=0;
        auto value=__atomic_load_n(&next,__ATOMIC_RELAXED);
        for(;;){
            if(value>static_cast<unsigned>(std::numeric_limits<int>::max()))std::terminate();
            if(__atomic_compare_exchange_n(&next,&value,value+1,false,__ATOMIC_RELAXED,__ATOMIC_RELAXED))
                return static_cast<int>(value);
        }
    }
    long& iword(int index){auto* selected=storage(index);if(selected)return selected->integer;failed_integer_=0;return failed_integer_;}
    void*& pword(int index){auto* selected=storage(index);if(selected)return selected->pointer;failed_pointer_=nullptr;return failed_pointer_;}
    void register_callback(event_callback function,int index){
        if(!function){storage_failure();return;}
        callbacks_=std::make_shared<callback_node>(callback_node{function,index,callbacks_});
    }
    static bool sync_with_stdio(bool value=true) noexcept { static bool enabled=true; return std::exchange(enabled,value); }
};

template<class C,class Traits> class basic_ios : public ios_base {
    basic_streambuf<C,Traits>* buffer_=nullptr;
    basic_ostream<C,Traits>* tied_=nullptr;
    iostate state_=badbit, exceptions_=goodbit;
    C fill_=C(' ');
protected:
    void storage_failure()override{setstate(badbit);}
    basic_ios()=default;
    void init(basic_streambuf<C,Traits>* buffer) {
        buffer_=buffer; state_=buffer?goodbit:badbit; tied_=nullptr; exceptions_=goodbit; fill_=widen(' ');
    }
    void set_rdbuf(basic_streambuf<C,Traits>* buffer) noexcept { buffer_=buffer; }
    void move(basic_ios& other) noexcept {
        move_format(other); state_=other.state_; exceptions_=other.exceptions_; fill_=other.fill_;
        tied_=std::exchange(other.tied_,nullptr);
    }
    void swap(basic_ios& other) noexcept {
        swap_format(other); std::swap(state_,other.state_); std::swap(exceptions_,other.exceptions_);
        std::swap(fill_,other.fill_); std::swap(tied_,other.tied_);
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
            std::terminate();
#endif
        }
    }
    void setstate(iostate state) { clear(state_|state); }
    void _M_setstate(iostate state) { setstate(state); }
    iostate exceptions() const noexcept { return exceptions_; }
    void exceptions(iostate mask) { exceptions_=mask; clear(state_); }
    basic_streambuf<C,Traits>* rdbuf() const noexcept { return buffer_; }
    basic_streambuf<C,Traits>* rdbuf(basic_streambuf<C,Traits>* buffer) { auto* old=buffer_; buffer_=buffer; clear(); return old; }
    basic_ostream<C,Traits>* tie() const noexcept { return tied_; }
    basic_ostream<C,Traits>* tie(basic_ostream<C,Traits>* stream) noexcept { return std::exchange(tied_,stream); }
    C fill() const noexcept { return fill_; }
    C fill(C character) noexcept { return std::exchange(fill_,character); }
    C widen(char character) const {return use_facet<ctype<C>>(this->getloc()).widen(character);}
    char narrow(C character,char fallback) const {return use_facet<ctype<C>>(this->getloc()).narrow(character,fallback);}
    std::locale imbue(const std::locale& value){auto old=ios_base::imbue(value);if(buffer_)buffer_->pubimbue(value);return old;}
    basic_ios& copyfmt(const basic_ios& other) {
        if(this!=&other) {
            call_callbacks(erase_event);
            copy_format(other);fill_=other.fill_;tied_=other.tied_;
            call_callbacks(copyfmt_event);
            exceptions(other.exceptions_);
        }
        return *this;
    }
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
#include "streambuf.hpp"
