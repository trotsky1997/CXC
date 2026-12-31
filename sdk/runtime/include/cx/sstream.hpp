// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_SSTREAM
#include <istream>
#include <algorithm>
#include <string_view>
#else
#include "istream.hpp"
#include <string_view>
#endif
namespace std {
template<class C,class Traits,class Alloc> class basic_stringbuf : public basic_streambuf<C,Traits> {
    using string_type=basic_string<C,Traits,Alloc>;
    string_type text_;
    size_t get_=0,put_=0;
    ios_base::openmode mode_;
    void reset_positions()noexcept{get_=0;put_=(mode_&(ios_base::ate|ios_base::app))?text_.size():0;}
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;using allocator_type=Alloc;
    explicit basic_stringbuf(ios_base::openmode mode=ios_base::in|ios_base::out):mode_(mode){}
    explicit basic_stringbuf(const string_type& text,ios_base::openmode mode=ios_base::in|ios_base::out):text_(text),mode_(mode){reset_positions();}
    explicit basic_stringbuf(string_type&& text,ios_base::openmode mode=ios_base::in|ios_base::out):text_(std::move(text)),mode_(mode){reset_positions();}
    basic_stringbuf(basic_stringbuf&& other)noexcept:basic_streambuf<C,Traits>(other),text_(std::move(other.text_)),get_(::cx::detail::streams::replace_value(other.get_,0)),put_(::cx::detail::streams::replace_value(other.put_,0)),mode_(other.mode_){}
    basic_stringbuf& operator=(basic_stringbuf&& other)noexcept{
        if(this!=&other){basic_streambuf<C,Traits>::operator=(other);text_=std::move(other.text_);get_=::cx::detail::streams::replace_value(other.get_,0);put_=::cx::detail::streams::replace_value(other.put_,0);mode_=other.mode_;}return *this;
    }
    basic_stringbuf(const basic_stringbuf&)=delete;basic_stringbuf& operator=(const basic_stringbuf&)=delete;
    ~basic_stringbuf()override=default;
    allocator_type get_allocator()const noexcept{return text_.get_allocator();}
    string_type str()const&{return text_;}
    string_type str()&&{auto result=std::move(text_);text_.clear();get_=put_=0;return result;}
    void str(const string_type& text){text_=text;reset_positions();}
    void str(string_type&& text){text_=std::move(text);reset_positions();}
    basic_string_view<C,Traits> view()const noexcept{return {text_.data(),text_.size()};}
    void swap(basic_stringbuf& other)noexcept{
        basic_streambuf<C,Traits>::swap(other);
        text_.swap(other.text_);::cx::detail::streams::swap_value(get_,other.get_);::cx::detail::streams::swap_value(put_,other.put_);::cx::detail::streams::swap_value(mode_,other.mode_);
    }
protected:
    int_type underflow()override{return (mode_&ios_base::in)&&get_<text_.size()?Traits::to_int_type(text_[get_]):Traits::eof();}
    int_type uflow()override{auto result=underflow();if(!Traits::eq_int_type(result,Traits::eof()))++get_;return result;}
    streamsize showmanyc()override{return (mode_&ios_base::in)?static_cast<streamsize>(text_.size()-get_):0;}
    streamsize xsgetn(C* destination,streamsize count)override{
        if(!(mode_&ios_base::in)||count<=0)return 0;
        const auto used=std::min(static_cast<size_t>(count),text_.size()-get_);
        if(used)Traits::move(destination,text_.data()+get_,used);
        get_+=used;return static_cast<streamsize>(used);
    }
    int_type overflow(int_type character=Traits::eof())override{
        if(!(mode_&ios_base::out))return Traits::eof();
        if(Traits::eq_int_type(character,Traits::eof()))return Traits::not_eof(character);
        if(mode_&ios_base::app)put_=text_.size();
        const auto value=Traits::to_char_type(character);
        if(put_==text_.size())text_.push_back(value);else text_[put_]=value;
        ++put_;return character;
    }
    streamsize xsputn(const C* source,streamsize count)override{
        if(!(mode_&ios_base::out)||count<=0)return 0;
        if(mode_&ios_base::app)put_=text_.size();
        const auto used=static_cast<size_t>(count);
        if(used>text_.max_size()-put_)return 0;
        const auto replaced=std::min(used,text_.size()-put_);
        // The self string splice handles aliases and grows only after reading
        // the old input. Overwrite existing characters, then extend high mark.
        text_.replace(put_,replaced,source,used);
        put_+=used;return count;
    }
    int_type pbackfail(int_type character=Traits::eof())override{
        if(!(mode_&ios_base::in)||!get_)return Traits::eof();
        if(Traits::eq_int_type(character,Traits::eof())){--get_;return Traits::not_eof(character);}
        auto value=Traits::to_char_type(character);
        if(!Traits::eq(value,text_[get_-1])&&!(mode_&ios_base::out))return Traits::eof();
        if(mode_&ios_base::out)text_[get_-1]=value;
        --get_;return character;
    }
    pos_type seekoff(off_type offset,ios_base::seekdir direction,ios_base::openmode mode)override{
        const auto selected=mode&(ios_base::in|ios_base::out);
        if(!selected||(mode_&selected)!=selected||(direction==ios_base::cur&&selected==(ios_base::in|ios_base::out)))return pos_type(off_type(-1));
        size_t base;
        if(direction==ios_base::beg)base=0;
        else if(direction==ios_base::end)base=text_.size();
        else if(direction==ios_base::cur)base=(selected&ios_base::in)?get_:put_;
        else return pos_type(off_type(-1));
        size_t position;
        if(offset<0){const auto magnitude=static_cast<unsigned long long>(-(offset+1))+1;if(magnitude>base)return pos_type(off_type(-1));position=base-static_cast<size_t>(magnitude);}
        else{const auto magnitude=static_cast<unsigned long long>(offset);if(magnitude>text_.size()-base)return pos_type(off_type(-1));position=base+static_cast<size_t>(magnitude);}
        if(selected&ios_base::in)get_=position;if(selected&ios_base::out)put_=position;
        return pos_type(static_cast<off_type>(position));
    }
    pos_type seekpos(pos_type position,ios_base::openmode mode)override{return seekoff(static_cast<off_type>(position),ios_base::beg,mode);}
    int sync()override{return 0;}
    basic_streambuf<C,Traits>* setbuf(C*,streamsize)override{return this;}
};
template<class C,class Traits,class Alloc> void swap(basic_stringbuf<C,Traits,Alloc>& a,basic_stringbuf<C,Traits,Alloc>& b)noexcept{a.swap(b);}
}
namespace cx::detail::streams {
template<class Base,class C,class Traits,class Alloc,unsigned Required,unsigned Default=Required>
class string_stream : public Base {
    std::basic_stringbuf<C,Traits,Alloc> buffer_;
    void attach()noexcept{std::basic_ios<C,Traits>::set_rdbuf(&buffer_);}
    void move_state(string_stream& other)noexcept{
        std::basic_ios<C,Traits>::move(other);
        if constexpr(std::is_base_of<std::basic_istream<C,Traits>,Base>::value)std::basic_istream<C,Traits>::__take_count(other);
    }
public:
    using char_type=C;using traits_type=Traits;using allocator_type=Alloc;
    using int_type=typename Traits::int_type;using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    explicit string_stream(std::ios_base::openmode mode=Default):Base(nullptr),buffer_(mode|Required){this->init(&buffer_);}
    explicit string_stream(const std::basic_string<C,Traits,Alloc>& text,std::ios_base::openmode mode=Default)
        :Base(nullptr),buffer_(text,mode|Required){this->init(&buffer_);}
    explicit string_stream(std::basic_string<C,Traits,Alloc>&& text,std::ios_base::openmode mode=Default)
        :Base(nullptr),buffer_(std::move(text),mode|Required){this->init(&buffer_);}
    string_stream(string_stream&& other)noexcept:Base(nullptr),buffer_(std::move(other.buffer_)){move_state(other);attach();}
    string_stream& operator=(string_stream&& other)noexcept{
        if(this!=&other){buffer_=std::move(other.buffer_);move_state(other);attach();}return *this;
    }
    string_stream(const string_stream&)=delete;string_stream& operator=(const string_stream&)=delete;
    std::basic_stringbuf<C,Traits,Alloc>* rdbuf()const noexcept{return const_cast<std::basic_stringbuf<C,Traits,Alloc>*>(&buffer_);}
    std::basic_string<C,Traits,Alloc> str()const&{return buffer_.str();}
    std::basic_string<C,Traits,Alloc> str()&&{return std::move(buffer_).str();}
    void str(const std::basic_string<C,Traits,Alloc>& text){buffer_.str(text);}
    void str(std::basic_string<C,Traits,Alloc>&& text){buffer_.str(std::move(text));}
    std::basic_string_view<C,Traits> view()const noexcept{return buffer_.view();}
    void swap(string_stream& other)noexcept{
        buffer_.swap(other.buffer_);std::basic_ios<C,Traits>::swap(other);
        if constexpr(std::is_base_of<std::basic_istream<C,Traits>,Base>::value)std::basic_istream<C,Traits>::__swap_count(other);
    }
};
}
namespace std {
template<class C,class Traits,class Alloc> class basic_istringstream
    :public cx::detail::streams::string_stream<basic_istream<C,Traits>,C,Traits,Alloc,ios_base::in>{
    using base=cx::detail::streams::string_stream<basic_istream<C,Traits>,C,Traits,Alloc,ios_base::in>;
public:
    using base::base;
    basic_istringstream()=default;
    basic_istringstream(basic_istringstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_istringstream& operator=(basic_istringstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_istringstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits,class Alloc> class basic_ostringstream
    :public cx::detail::streams::string_stream<basic_ostream<C,Traits>,C,Traits,Alloc,ios_base::out>{
    using base=cx::detail::streams::string_stream<basic_ostream<C,Traits>,C,Traits,Alloc,ios_base::out>;
public:
    using base::base;
    basic_ostringstream()=default;
    basic_ostringstream(basic_ostringstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_ostringstream& operator=(basic_ostringstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_ostringstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits,class Alloc> class basic_stringstream
    :public cx::detail::streams::string_stream<basic_iostream<C,Traits>,C,Traits,Alloc,0,ios_base::in|ios_base::out>{
    using base=cx::detail::streams::string_stream<basic_iostream<C,Traits>,C,Traits,Alloc,0,ios_base::in|ios_base::out>;
public:
    using base::base;
    basic_stringstream()=default;
    basic_stringstream(basic_stringstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_stringstream& operator=(basic_stringstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_stringstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits,class Alloc> void swap(basic_istringstream<C,Traits,Alloc>& a,basic_istringstream<C,Traits,Alloc>& b)noexcept{a.swap(b);}
template<class C,class Traits,class Alloc> void swap(basic_ostringstream<C,Traits,Alloc>& a,basic_ostringstream<C,Traits,Alloc>& b)noexcept{a.swap(b);}
template<class C,class Traits,class Alloc> void swap(basic_stringstream<C,Traits,Alloc>& a,basic_stringstream<C,Traits,Alloc>& b)noexcept{a.swap(b);}
}
