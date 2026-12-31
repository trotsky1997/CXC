// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_STREAMBUF
#include <ios>
#else
#include "ios.hpp"
#endif
#include "stream_value_ops.hpp"
namespace std {
template<class C,class Traits> class basic_streambuf {
    C* get_begin_=nullptr; C* get_current_=nullptr; C* get_end_=nullptr;
    C* put_begin_=nullptr; C* put_current_=nullptr; C* put_end_=nullptr;
    std::locale locale_;
public:
    using char_type=C; using traits_type=Traits; using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type; using off_type=typename Traits::off_type;
    virtual ~basic_streambuf()=default;
    // Native buffers can distinguish an underlying read error from clean EOF.
    virtual bool __io_failed()const noexcept{return false;}
    virtual void __set_emit_on_sync(bool)noexcept{}
    virtual bool __emit_sync(){return true;}
    std::locale getloc()const noexcept{return locale_;}
    std::locale pubimbue(const std::locale& selected){auto previous=locale_;imbue(selected);locale_=selected;return previous;}
    int_type sgetc(){return get_current_&&get_current_!=get_end_?Traits::to_int_type(*get_current_):underflow();}
    int_type sbumpc(){return get_current_&&get_current_!=get_end_?Traits::to_int_type(*get_current_++):uflow();}
    int_type snextc(){return Traits::eq_int_type(sbumpc(),Traits::eof())?Traits::eof():sgetc();}
    streamsize sgetn(C* destination,streamsize count){return count>0?xsgetn(destination,count):0;}
    streamsize sputn(const C* source,streamsize count){return count>0?xsputn(source,count):0;}
    int_type sputc(C character){
        if(put_current_&&put_current_!=put_end_){*put_current_++=character;return Traits::to_int_type(character);}
        return overflow(Traits::to_int_type(character));
    }
    int_type sungetc(){if(get_current_&&get_current_!=get_begin_)return Traits::to_int_type(*--get_current_);return pbackfail();}
    int_type sputbackc(C character){
        if(get_current_&&get_current_!=get_begin_&&Traits::eq(get_current_[-1],character))return Traits::to_int_type(*--get_current_);
        return pbackfail(Traits::to_int_type(character));
    }
    streamsize in_avail(){return get_current_&&get_current_!=get_end_?get_end_-get_current_:showmanyc();}
    int pubsync(){return sync();}
    basic_streambuf* pubsetbuf(C* buffer,streamsize count){return setbuf(buffer,count);}
    pos_type pubseekoff(off_type offset,ios_base::seekdir direction,ios_base::openmode mode=ios_base::in|ios_base::out){return seekoff(offset,direction,mode);}
    pos_type pubseekpos(pos_type position,ios_base::openmode mode=ios_base::in|ios_base::out){return seekpos(position,mode);}
protected:
    basic_streambuf()=default;
    basic_streambuf(const basic_streambuf&)=default;
    basic_streambuf& operator=(const basic_streambuf&)=default;
    void swap(basic_streambuf& other)noexcept{
        ::cx::detail::streams::swap_value(get_begin_,other.get_begin_);::cx::detail::streams::swap_value(get_current_,other.get_current_);::cx::detail::streams::swap_value(get_end_,other.get_end_);
        ::cx::detail::streams::swap_value(put_begin_,other.put_begin_);::cx::detail::streams::swap_value(put_current_,other.put_current_);::cx::detail::streams::swap_value(put_end_,other.put_end_);
        std::swap(locale_,other.locale_);
    }
    virtual void imbue(const std::locale&){}
    C* eback()const noexcept{return get_begin_;} C* gptr()const noexcept{return get_current_;} C* egptr()const noexcept{return get_end_;}
    C* pbase()const noexcept{return put_begin_;} C* pptr()const noexcept{return put_current_;} C* epptr()const noexcept{return put_end_;}
    void setg(C* first,C* current,C* last)noexcept{get_begin_=first;get_current_=current;get_end_=last;}
    void setp(C* first,C* last)noexcept{put_begin_=put_current_=first;put_end_=last;}
    void gbump(int count)noexcept{if(count)get_current_+=count;}
    void pbump(int count)noexcept{if(count)put_current_+=count;}
    virtual int_type underflow(){return Traits::eof();}
    virtual int_type uflow(){auto result=underflow();if(!Traits::eq_int_type(result,Traits::eof())&&get_current_&&get_current_!=get_end_)++get_current_;return result;}
    virtual int_type overflow(int_type=Traits::eof()){return Traits::eof();}
    virtual int_type pbackfail(int_type=Traits::eof()){return Traits::eof();}
    virtual streamsize showmanyc(){return 0;}
    virtual streamsize xsgetn(C* destination,streamsize count){
        streamsize done=0;for(;done<count;++done){auto value=sbumpc();if(Traits::eq_int_type(value,Traits::eof()))break;destination[done]=Traits::to_char_type(value);}return done;
    }
    virtual streamsize xsputn(const C* source,streamsize count){
        streamsize done=0;for(;done<count;++done)if(Traits::eq_int_type(sputc(source[done]),Traits::eof()))break;return done;
    }
    virtual int sync(){return 0;}
    virtual basic_streambuf* setbuf(C*,streamsize){return this;}
    virtual pos_type seekoff(off_type,ios_base::seekdir,ios_base::openmode){return pos_type(off_type(-1));}
    virtual pos_type seekpos(pos_type,ios_base::openmode){return pos_type(off_type(-1));}
};
}
