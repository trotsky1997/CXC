// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_OSTREAM
#include <streambuf>
#include <cx/native_stream_number.hpp>
#include <string_view>
#else
#include "streambuf.hpp"
#include "number_locale.hpp"
#include <charconv>
#include <limits>
#include <string>
#include <type_traits>
#endif
namespace std {
template<class C,class Traits> class basic_ostream : virtual public basic_ios<C,Traits> {
    template<class F> void guarded(F&& operation,ios_base::iostate error=ios_base::badbit) {
#if defined(__cpp_exceptions)
        try { operation(); } catch(...) {
#ifdef CX_NATIVE_SELECTED_OSTREAM
            if(this->record_exception(error))throw;
#else
            this->setstate(error);
#endif
        }
#else
        (void)error;operation();
#endif
    }
#ifdef CX_NATIVE_SELECTED_OSTREAM
    // The sentry destructor must not propagate sync failures, including
    // those for which explicit flush() would rethrow a buffer exception.
    void sync_unitbuf() noexcept {
#if defined(__cpp_exceptions)
        try {
#endif
            if(this->rdbuf()->pubsync()!=-1)return;
#if defined(__cpp_exceptions)
        }catch(...){}
#endif
        this->record_exception(ios_base::badbit);
    }
#endif
    void raw(const C* text,streamsize count) {
        if(this->good()&&this->rdbuf()->sputn(text,count)!=count)this->setstate(ios_base::badbit);
    }
    void ascii(const char* text,size_t count) {
        for(size_t i=0;i<count&&this->good();++i)
            if(Traits::eq_int_type(this->rdbuf()->sputc(this->widen(text[i])),Traits::eof()))this->setstate(ios_base::badbit);
    }
    void padding(size_t count) {
        for(size_t i=0;i<count&&this->good();++i)
            if(Traits::eq_int_type(this->rdbuf()->sputc(this->fill()),Traits::eof()))this->setstate(ios_base::badbit);
    }
    template<class Emit> basic_ostream& field(const char* prefix,size_t prefix_size,size_t body_size,Emit emit) {
        sentry guard(*this);
        auto width=this->width(0);
        if(!guard)return *this;
        const auto size=prefix_size+body_size;
        const auto pad=width>0&&static_cast<size_t>(width)>size?static_cast<size_t>(width)-size:0;
        const auto adjust=this->flags()&ios_base::adjustfield;
        guarded([&]{
            if(adjust!=ios_base::left&&adjust!=ios_base::internal)padding(pad);
            ascii(prefix,prefix_size);
            if(adjust==ios_base::internal)padding(pad);
            if(this->good())emit();
            if(adjust==ios_base::left)padding(pad);
        });
        return *this;
    }
#ifdef CX_NATIVE_SELECTED_OSTREAM
    basic_ostream& digits(unsigned long long magnitude,unsigned base,const char* prefix,size_t used,bool upper) {
        const char* alphabet=upper?"0123456789ABCDEF":"0123456789abcdef";
        char buffer[24];
        size_t first=sizeof(buffer);
        do { buffer[--first]=alphabet[magnitude%base]; magnitude/=base; } while(magnitude);
        const char* text=buffer+first;
        const auto count=sizeof(buffer)-first;
        return field(prefix,used,count,[&]{raw(text,static_cast<streamsize>(count));});
    }
    template<class I> basic_ostream& integer(I value) {
        if(!this->good()){this->width(0);sentry guard(*this);return *this;}
        auto flags=this->flags();
        const auto selected=flags&ios_base::basefield;
        const unsigned base=selected==ios_base::hex?16:selected==ios_base::oct?8:10;
        const bool upper=flags&ios_base::uppercase;
        const bool negative=base==10&&value<0;
        auto magnitude=static_cast<unsigned long long>(value);
        if(negative)magnitude=0ULL-magnitude;
        if constexpr(sizeof(I)<8){if(base!=10)magnitude&=(1ULL<<(8*sizeof(I)))-1;}
        const char* prefix=nullptr;
        size_t used=0;
        if(negative){prefix="-";used=1;}
        else if(base==10&&numeric_limits<I>::is_signed&&(flags&ios_base::showpos)){prefix="+";used=1;}
        else if(base!=10&&magnitude&&(flags&ios_base::showbase)){
            prefix=base==8?"0":upper?"0X":"0x";used=base==8?1:2;
        }
        return digits(magnitude,base,prefix,used,upper);
    }
    basic_ostream& floating(double value) {
        if(!this->good()){this->width(0);sentry guard(*this);return *this;}
        const auto flags=this->flags();
        const auto mode=flags&ios_base::floatfield;
        const char style=mode==ios_base::floatfield?'a':mode==ios_base::scientific?'e':mode==ios_base::fixed?'f':'g';
        const auto precision=this->precision();
        string text;
        if(precision>numeric_limits<int>::max()||!cx::rt::stream_number(text,value,style,
               precision<0?6:static_cast<int>(precision),flags&ios_base::uppercase,flags&ios_base::showpoint,flags&ios_base::showpos)){
            this->width(0);this->setstate(ios_base::badbit);return *this;
        }
        const auto sign=(text[0]=='-'||text[0]=='+')?1u:0u;
        const auto count=static_cast<streamsize>(text.size()-sign);
        return field(text.data(),sign,count,[&]{raw(text.data()+sign,count);});
    }
#else
    template<class I> basic_ostream& integer(I value) {
        if(!this->good()){this->width(0);sentry guard(*this);return *this;}
        using U=make_unsigned_t<I>;
        const auto base_flags=this->flags()&ios_base::basefield;
        const int base=base_flags==ios_base::hex?16:base_flags==ios_base::oct?8:10;
        U magnitude=static_cast<U>(value);
        bool negative=false;
        if constexpr(is_signed_v<I>){negative=base==10&&value<0;if(negative)magnitude=U(0)-magnitude;}
        char text[numeric_limits<U>::digits+1];
        const auto converted=std::to_chars(text,text+sizeof(text),magnitude,base);
        if(converted.ec!=errc{}){this->setstate(ios_base::failbit);return *this;}
        const auto count=static_cast<size_t>(converted.ptr-text);
        if(this->flags()&ios_base::uppercase)for(size_t i=0;i<count;++i)if(text[i]>='a'&&text[i]<='f')text[i]=char(text[i]-'a'+'A');
        char prefix[3];size_t used=0;
        if(negative)prefix[used++]='-';
        else if constexpr(is_signed_v<I>)if(base==10&&(this->flags()&ios_base::showpos))prefix[used++]='+';
        if((this->flags()&ios_base::showbase)&&magnitude){
            if(base==16){prefix[used++]='0';prefix[used++]=(this->flags()&ios_base::uppercase)?'X':'x';}
            else if(base==8)prefix[used++]='0';
        }
        basic_string<C> localized;
        guarded([&]{localized=cx::detail::locales::number<C>(string_view(text,count),this->getloc(),true);});
        return field(prefix,used,localized.size(),[&]{raw(localized.data(),static_cast<streamsize>(localized.size()));});
    }
    template<class F> basic_ostream& floating(F value) {
        if(!this->good()){this->width(0);sentry guard(*this);return *this;}
        const auto style_flags=this->flags()&ios_base::floatfield;
        const auto style=style_flags==ios_base::fixed?chars_format::fixed:style_flags==ios_base::scientific?chars_format::scientific:
            style_flags==ios_base::floatfield?chars_format::hex:chars_format::general;
        auto precision=this->precision();
        if(precision>numeric_limits<int>::max()){this->setstate(ios_base::failbit);return *this;}
        const int digits=style==chars_format::hex?-1:precision<0?6:static_cast<int>(precision);
        const cx::detail::fp::representation body(value,style,digits,(this->flags()&ios_base::uppercase)!=0,(this->flags()&ios_base::showpoint)!=0);
        char prefix[3];size_t used=0;
        if(body.negative)prefix[used++]='-';else if(this->flags()&ios_base::showpos)prefix[used++]='+';
        if(style==chars_format::hex&&!body.special){prefix[used++]='0';prefix[used++]=(this->flags()&ios_base::uppercase)?'X':'x';}
        basic_string<C> localized;
        guarded([&]{string text;auto emit=[&](string_view chunk){text.append(chunk);};body.emit(emit);
            localized=cx::detail::locales::number<C>(string_view(text.data(),text.size()),this->getloc(),!body.special,true,style==chars_format::hex);});
        return field(prefix,used,localized.size(),[&]{raw(localized.data(),static_cast<streamsize>(localized.size()));});
    }
#endif
protected:
    basic_ostream()=default;
    basic_ostream(basic_ostream&& other){this->move(other);}
    void swap(basic_ostream& other)noexcept{basic_ios<C,Traits>::swap(other);}
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    explicit basic_ostream(basic_streambuf<C,Traits>* buffer){this->init(buffer);}
    ~basic_ostream()override=default;
    basic_ostream(const basic_ostream&)=delete;basic_ostream& operator=(const basic_ostream&)=delete;
    class sentry {
        basic_ostream& stream_;bool ready_;
    public:
        explicit sentry(basic_ostream& stream):stream_(stream),ready_(stream.good()){
            if(ready_&&stream.tie()&&stream.tie()!=&stream)stream.tie()->flush();
#ifdef CX_NATIVE_SELECTED_OSTREAM
            if(stream.bad())stream.setstate(ios_base::failbit);
#endif
            ready_=stream.good();
        }
        explicit operator bool()const noexcept{return ready_;}
        ~sentry()noexcept{
            if(ready_&&stream_.good()&&(stream_.flags()&ios_base::unitbuf))
#ifdef CX_NATIVE_SELECTED_OSTREAM
                stream_.sync_unitbuf();
#else
                stream_.guarded([&]{if(stream_.rdbuf()->pubsync()==-1)stream_.setstate(ios_base::badbit);});
#endif
        }
    };
    basic_ostream& operator<<(basic_ostream&(*manipulator)(basic_ostream&)){return manipulator(*this);}
    basic_ostream& operator<<(basic_ios<C,Traits>&(*manipulator)(basic_ios<C,Traits>&)){manipulator(*this);return *this;}
    basic_ostream& operator<<(ios_base&(*manipulator)(ios_base&)){manipulator(*this);return *this;}
    basic_ostream& operator<<(short value){return integer(value);}basic_ostream& operator<<(unsigned short value){return integer(value);}
    basic_ostream& operator<<(int value){return integer(value);}basic_ostream& operator<<(unsigned value){return integer(value);}
    basic_ostream& operator<<(long value){return integer(value);}basic_ostream& operator<<(unsigned long value){return integer(value);}
    basic_ostream& operator<<(long long value){return integer(value);}basic_ostream& operator<<(unsigned long long value){return integer(value);}
    basic_ostream& operator<<(float value){return floating(value);}basic_ostream& operator<<(double value){return floating(value);}
    // The self scalar conversion ABI currently supports binary32/binary64.
    basic_ostream& operator<<(long double)=delete;
    basic_ostream& operator<<(bool value){
        if(!this->good()){this->width(0);sentry guard(*this);return *this;}
        if(!(this->flags()&ios_base::boolalpha))return integer(int(value));
#ifdef CX_NATIVE_SELECTED_OSTREAM
        return value?__formatted("true",4):__formatted("false",5);
    }
    basic_ostream& operator<<(C character){return __formatted(&character,1);}
    basic_ostream& operator<<(signed char character){return *this<<static_cast<char>(character);}
    basic_ostream& operator<<(unsigned char character){return *this<<static_cast<char>(character);}
    basic_ostream& operator<<(const C* text){
        if(!text){this->setstate(ios_base::badbit);return *this;}
        return __formatted(text,static_cast<streamsize>(Traits::length(text)));
    }
    basic_ostream& operator<<(const void* pointer){
        if(!pointer)return __formatted("0",1);
        return digits(reinterpret_cast<__UINTPTR_TYPE__>(pointer),16,"0x",2,false);
    }
#else
        basic_string<C> text;guarded([&]{const auto selected=this->getloc();const auto& punctuation=use_facet<numpunct<C>>(selected);text=value?punctuation.truename():punctuation.falsename();});
        return field(nullptr,0,text.size(),[&]{raw(text.data(),static_cast<streamsize>(text.size()));});
    }
    basic_ostream& operator<<(C character){return __formatted(std::addressof(character),1);}
    basic_ostream& operator<<(char character) requires (!is_same_v<C,char>){C converted{};guarded([&]{converted=this->widen(character);});return __formatted(&converted,1);}
    basic_ostream& operator<<(signed char character) requires is_same_v<C,char>{return *this<<static_cast<char>(character);}
    basic_ostream& operator<<(unsigned char character) requires is_same_v<C,char>{return *this<<static_cast<char>(character);}
    basic_ostream& operator<<(const C* text){
        if(!text){this->setstate(ios_base::badbit);return *this;}
        return __formatted(text,static_cast<streamsize>(Traits::length(text)));
    }
    basic_ostream& operator<<(const char* text) requires (!is_same_v<C,char>){
        if(!text){this->setstate(ios_base::badbit);return *this;}
        const auto count=char_traits<char>::length(text);return field(nullptr,0,count,[&]{ascii(text,count);});
    }
    basic_ostream& operator<<(const void* pointer){
        char text[2*sizeof(void*)+1];auto value=reinterpret_cast<__UINTPTR_TYPE__>(pointer);
        auto converted=std::to_chars(text,text+sizeof(text),value,16);const auto count=static_cast<size_t>(converted.ptr-text);
        return field("0x",2,count,[&]{ascii(text,count);});
    }
#endif
    basic_ostream& operator<<(basic_streambuf<C,Traits>* source){
        sentry guard(*this);if(!guard)return *this;
        if(!source){this->setstate(ios_base::badbit);return *this;}
        bool inserted=false;
        guarded([&]{
            for(;;){
                const auto next=source->sgetc();
                if(Traits::eq_int_type(next,Traits::eof())){
                    if(source->__io_failed())this->setstate(ios_base::badbit);
                    break;
                }
                // Commit consumption only after the destination accepted the
                // character. A short destination preserves the source suffix.
                if(Traits::eq_int_type(this->rdbuf()->sputc(Traits::to_char_type(next)),Traits::eof()))break;
                inserted=true;source->sbumpc();
            }
#ifdef CX_NATIVE_SELECTED_OSTREAM
        },ios_base::failbit); // An exception during streambuf extraction.
#else
        });
#endif
        if(!inserted)this->setstate(ios_base::failbit);
        return *this;
    }
    basic_ostream& operator<<(const volatile void* pointer){return *this<<const_cast<const void*>(pointer);}
    basic_ostream& operator<<(nullptr_t){const char* text="nullptr";return field(nullptr,0,7,[&]{ascii(text,7);});}
    basic_ostream& __formatted(const C* text,streamsize count){
        if(count<0||(!text&&count)){this->setstate(ios_base::badbit);return *this;}
        return field(nullptr,0,static_cast<size_t>(count),[&]{raw(text,count);});
    }
    basic_ostream& put(C character){sentry guard(*this);if(guard)guarded([&]{if(Traits::eq_int_type(this->rdbuf()->sputc(character),Traits::eof()))this->setstate(ios_base::badbit);});return *this;}
    basic_ostream& write(const C* text,streamsize count){
        sentry guard(*this);if(guard){if(count<0||(!text&&count))this->setstate(ios_base::badbit);else guarded([&]{raw(text,count);});}return *this;
    }
    basic_ostream& flush(){sentry guard(*this);if(guard)guarded([&]{if(this->rdbuf()->pubsync()==-1)this->setstate(ios_base::badbit);});return *this;}
    pos_type tellp(){if(this->fail())return pos_type(off_type(-1));return this->rdbuf()->pubseekoff(0,ios_base::cur,ios_base::out);}
    basic_ostream& seekp(pos_type position){if(!this->fail()&&this->rdbuf()->pubseekpos(position,ios_base::out)==pos_type(off_type(-1)))this->setstate(ios_base::failbit);return *this;}
    basic_ostream& seekp(off_type offset,ios_base::seekdir direction){if(!this->fail()&&this->rdbuf()->pubseekoff(offset,direction,ios_base::out)==pos_type(off_type(-1)))this->setstate(ios_base::failbit);return *this;}
};
template<class C,class Traits> basic_ostream<C,Traits>& __ostream_insert(basic_ostream<C,Traits>& stream,const C* text,streamsize count){return stream.__formatted(text,count);}
template<class C,class Traits,class Alloc> basic_ostream<C,Traits>& operator<<(basic_ostream<C,Traits>& stream,const basic_string<C,Traits,Alloc>& text){return __ostream_insert(stream,text.data(),static_cast<streamsize>(text.size()));}
#ifdef CX_NATIVE_SELECTED_OSTREAM
template<class C,class Traits> basic_ostream<C,Traits>& operator<<(basic_ostream<C,Traits>& stream,basic_string_view<C,Traits> text){
    return stream.__formatted(text.data(),static_cast<streamsize>(text.size()));
}
#endif
template<class C,class Traits> basic_ostream<C,Traits>& endl(basic_ostream<C,Traits>& stream){return stream.put(stream.widen('\n')).flush();}
template<class C,class Traits> basic_ostream<C,Traits>& ends(basic_ostream<C,Traits>& stream){return stream.put(C());}
template<class C,class Traits> basic_ostream<C,Traits>& flush(basic_ostream<C,Traits>& stream){return stream.flush();}
}
