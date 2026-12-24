// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "istream.hpp"
#include "span.hpp"
#include <climits>
#include <utility>

namespace std {
template<class C,class Traits> class basic_spanbuf : public basic_streambuf<C,Traits> {
public:
    using char_type=C;
    using traits_type=Traits;
    using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;
    using off_type=typename Traits::off_type;
private:
    using base=basic_streambuf<C,Traits>;
    std::span<C> storage_;
    ios_base::openmode mode_;

    size_t input_position() const noexcept {
        return this->eback()?static_cast<size_t>(this->gptr()-this->eback()):0;
    }
    size_t output_position() const noexcept {
        return this->pbase()?static_cast<size_t>(this->pptr()-this->pbase()):0;
    }
    C* pointer_at(size_t n) const noexcept {
        return n?storage_.data()+n:storage_.data();
    }
    void advance_put(size_t n) noexcept {
        while(n>static_cast<size_t>(INT_MAX)){
            this->pbump(INT_MAX);
            n-=static_cast<size_t>(INT_MAX);
        }
        if(n)this->pbump(static_cast<int>(n));
    }
    void positions(size_t input,size_t output) noexcept {
        if(mode_&ios_base::in)
            this->setg(storage_.data(),pointer_at(input),pointer_at(storage_.size()));
        else
            this->setg(nullptr,nullptr,nullptr);
        if(mode_&ios_base::out){
            this->setp(storage_.data(),pointer_at(storage_.size()));
            advance_put(output);
        }else{
            this->setp(nullptr,nullptr);
        }
    }
    void reset() noexcept {
        positions(0,(mode_&ios_base::out)&&(mode_&ios_base::ate)?storage_.size():0);
    }
    static pos_type failure() {return pos_type(off_type(-1));}
    bool offset_position(size_t origin,off_type off,size_t& result) const noexcept {
        if(off<0){
            const auto magnitude=static_cast<unsigned long long>(-(off+1))+1;
            if(magnitude>origin)return false;
            result=origin-static_cast<size_t>(magnitude);
        }else{
            const auto magnitude=static_cast<unsigned long long>(off);
            if(magnitude>storage_.size()-origin)return false;
            result=origin+static_cast<size_t>(magnitude);
        }
        return true;
    }
public:
    explicit basic_spanbuf(ios_base::openmode mode=ios_base::in|ios_base::out)
        :storage_(),mode_(mode){reset();}
    explicit basic_spanbuf(std::span<C> buffer,ios_base::openmode mode=ios_base::in|ios_base::out)
        :storage_(buffer),mode_(mode){reset();}
    basic_spanbuf(const basic_spanbuf&)=delete;
    basic_spanbuf& operator=(const basic_spanbuf&)=delete;
    basic_spanbuf(basic_spanbuf&& other) noexcept
        :base(other),storage_(other.storage_),mode_(other.mode_){
        positions(other.input_position(),other.output_position());
        other.storage_={};
        other.reset();
    }
    basic_spanbuf& operator=(basic_spanbuf&& other) noexcept {
        if(this!=&other){
            const auto input=other.input_position(),output=other.output_position();
            base::operator=(other);
            storage_=other.storage_;
            mode_=other.mode_;
            positions(input,output);
            other.storage_={};
            other.reset();
        }
        return *this;
    }
    ~basic_spanbuf() override=default;
    std::span<C> span() const noexcept {
        return {storage_.data(),(mode_&ios_base::out)?output_position():storage_.size()};
    }
    void span(std::span<C> buffer) noexcept {
        storage_=buffer;
        reset();
    }
    void swap(basic_spanbuf& other) noexcept {
        if(this==&other)return;
        const auto input=input_position(),output=output_position();
        const auto other_input=other.input_position(),other_output=other.output_position();
        base::swap(other);
        std::swap(storage_,other.storage_);
        std::swap(mode_,other.mode_);
        positions(other_input,other_output);
        other.positions(input,output);
    }
protected:
    int_type underflow() override {return Traits::eof();}
    int_type overflow(int_type character=Traits::eof()) override {
        if((mode_&ios_base::out)&&Traits::eq_int_type(character,Traits::eof()))
            return Traits::not_eof(character);
        return Traits::eof();
    }
    streamsize showmanyc() override {return 0;}
    streamsize xsgetn(C* destination,streamsize count) override {
        if(!(mode_&ios_base::in)||count<=0)return 0;
        const size_t available=storage_.size()-input_position();
        const size_t requested=static_cast<size_t>(count);
        const size_t used=requested<available?requested:available;
        if(used){
            Traits::move(destination,this->gptr(),used);
            size_t remaining=used;
            while(remaining>static_cast<size_t>(INT_MAX)){
                this->gbump(INT_MAX);
                remaining-=static_cast<size_t>(INT_MAX);
            }
            if(remaining)this->gbump(static_cast<int>(remaining));
        }
        return static_cast<streamsize>(used);
    }
    streamsize xsputn(const C* source,streamsize count) override {
        if(!(mode_&ios_base::out)||count<=0)return 0;
        const size_t available=storage_.size()-output_position();
        const size_t requested=static_cast<size_t>(count);
        const size_t used=requested<available?requested:available;
        if(used){
            Traits::move(this->pptr(),source,used);
            advance_put(used);
        }
        return static_cast<streamsize>(used);
    }
    pos_type seekoff(off_type off,ios_base::seekdir direction,ios_base::openmode mode) override {
        const auto selected=mode&(ios_base::in|ios_base::out);
        if(!selected||(mode_&selected)!=selected ||
           (direction==ios_base::cur&&selected==(ios_base::in|ios_base::out)))return failure();
        if(direction!=ios_base::beg&&direction!=ios_base::cur&&direction!=ios_base::end)return failure();
        size_t input=input_position(),output=output_position();
        size_t new_input=input,new_output=output;
        if(selected&ios_base::in){
            const size_t origin=direction==ios_base::beg?0:
                direction==ios_base::end?storage_.size():input;
            if(!offset_position(origin,off,new_input))return failure();
        }
        if(selected&ios_base::out){
            const size_t origin=direction==ios_base::beg?0:
                direction==ios_base::end?storage_.size():output;
            if(!offset_position(origin,off,new_output))return failure();
        }
        if(selected==(ios_base::in|ios_base::out)&&new_input!=new_output)return failure();
        positions(new_input,new_output);
        return pos_type(static_cast<off_type>((selected&ios_base::in)?new_input:new_output));
    }
    pos_type seekpos(pos_type pos,ios_base::openmode mode) override {
        return seekoff(static_cast<off_type>(pos),ios_base::beg,mode);
    }
};
template<class C,class Traits> void swap(basic_spanbuf<C,Traits>& a,basic_spanbuf<C,Traits>& b) noexcept {a.swap(b);}
using spanbuf=basic_spanbuf<char>;
using wspanbuf=basic_spanbuf<wchar_t>;

// Input streams accept const storage. Only the input sequence is enabled, so
// the buffer never writes through the pointer obtained from a const span.
}
namespace cx::detail::streams {
template<class C,class Traits>
std::span<C> input_span(std::span<const C> buffer) noexcept {
    return {const_cast<C*>(buffer.data()),buffer.size()};
}
template<class Base,class C,class Traits>
class span_stream : public Base {
    std::basic_spanbuf<C,Traits> buffer_;
    void attach() noexcept {std::basic_ios<C,Traits>::set_rdbuf(&buffer_);}
    void move_state(span_stream& other) noexcept {
        std::basic_ios<C,Traits>::move(other);
        if constexpr(std::is_base_of_v<std::basic_istream<C,Traits>,Base>)
            std::basic_istream<C,Traits>::__take_count(other);
    }
protected:
    span_stream(std::span<C> buffer,std::ios_base::openmode mode)
        :Base(nullptr),buffer_(buffer,mode){this->init(&buffer_);}
    span_stream(span_stream&& other) noexcept
        :Base(nullptr),buffer_(std::move(other.buffer_)){move_state(other);attach();}
    span_stream& operator=(span_stream&& other) noexcept {
        if(this!=&other){buffer_=std::move(other.buffer_);move_state(other);attach();}
        return *this;
    }
    span_stream(const span_stream&)=delete;
    span_stream& operator=(const span_stream&)=delete;
public:
    using char_type=C;
    using traits_type=Traits;
    using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;
    using off_type=typename Traits::off_type;
    std::basic_spanbuf<C,Traits>* rdbuf() const noexcept {
        return const_cast<std::basic_spanbuf<C,Traits>*>(&buffer_);
    }
    std::span<C> span() const noexcept {return buffer_.span();}
    void swap(span_stream& other) noexcept {
        buffer_.swap(other.buffer_);
        std::basic_ios<C,Traits>::swap(other);
        if constexpr(std::is_base_of_v<std::basic_istream<C,Traits>,Base>)
            std::basic_istream<C,Traits>::__swap_count(other);
    }
};
}
namespace std {
template<class C,class Traits> class basic_ispanstream
    :public cx::detail::streams::span_stream<basic_istream<C,Traits>,C,Traits> {
    using base=cx::detail::streams::span_stream<basic_istream<C,Traits>,C,Traits>;
public:
    basic_ispanstream():basic_ispanstream(std::span<const C>{}){}
    explicit basic_ispanstream(std::span<const C> buffer,ios_base::openmode mode=ios_base::in)
        :base(cx::detail::streams::input_span<C,Traits>(buffer),(mode|ios_base::in)&~ios_base::out){}
    template<ranges::borrowed_range R>
        requires (!is_same_v<remove_cvref_t<R>,basic_ispanstream> &&
                  is_convertible_v<R,std::span<const C>>)
    explicit basic_ispanstream(R&& buffer,ios_base::openmode mode=ios_base::in)
        :basic_ispanstream(std::span<const C>(std::forward<R>(buffer)),mode){}
    basic_ispanstream(basic_ispanstream&& other) noexcept
        :basic_ios<C,Traits>(),base(std::move(other)){}
    basic_ispanstream& operator=(basic_ispanstream&& other) noexcept {
        base::operator=(std::move(other));return *this;
    }
    void span(std::span<const C> buffer) noexcept {
        this->rdbuf()->span(cx::detail::streams::input_span<C,Traits>(buffer));
    }
    template<ranges::borrowed_range R>
        requires is_convertible_v<R,std::span<const C>>
    void span(R&& buffer) noexcept(noexcept(std::span<const C>(std::forward<R>(buffer)))) {
        span(std::span<const C>(std::forward<R>(buffer)));
    }
    std::span<const C> span() const noexcept {
        const auto buffer=this->rdbuf()->span();
        return {buffer.data(),buffer.size()};
    }
    void swap(basic_ispanstream& other) noexcept {base::swap(other);}
};
template<class C,class Traits> class basic_ospanstream
    :public cx::detail::streams::span_stream<basic_ostream<C,Traits>,C,Traits> {
    using base=cx::detail::streams::span_stream<basic_ostream<C,Traits>,C,Traits>;
public:
    basic_ospanstream():basic_ospanstream(std::span<C>{}){}
    explicit basic_ospanstream(std::span<C> buffer,ios_base::openmode mode=ios_base::out)
        :base(buffer,mode|ios_base::out){}
    basic_ospanstream(basic_ospanstream&& other) noexcept
        :basic_ios<C,Traits>(),base(std::move(other)){}
    basic_ospanstream& operator=(basic_ospanstream&& other) noexcept {
        base::operator=(std::move(other));return *this;
    }
    using base::span;
    void span(std::span<C> buffer) noexcept {this->rdbuf()->span(buffer);}
    void swap(basic_ospanstream& other) noexcept {base::swap(other);}
};
template<class C,class Traits> class basic_spanstream
    :public cx::detail::streams::span_stream<basic_iostream<C,Traits>,C,Traits> {
    using base=cx::detail::streams::span_stream<basic_iostream<C,Traits>,C,Traits>;
public:
    basic_spanstream():basic_spanstream(std::span<C>{}){}
    explicit basic_spanstream(std::span<C> buffer,ios_base::openmode mode=ios_base::in|ios_base::out)
        :base(buffer,mode){}
    basic_spanstream(basic_spanstream&& other) noexcept
        :basic_ios<C,Traits>(),base(std::move(other)){}
    basic_spanstream& operator=(basic_spanstream&& other) noexcept {
        base::operator=(std::move(other));return *this;
    }
    using base::span;
    void span(std::span<C> buffer) noexcept {this->rdbuf()->span(buffer);}
    void swap(basic_spanstream& other) noexcept {base::swap(other);}
};
template<class C,class Traits> void swap(basic_ispanstream<C,Traits>& a,basic_ispanstream<C,Traits>& b) noexcept {a.swap(b);}
template<class C,class Traits> void swap(basic_ospanstream<C,Traits>& a,basic_ospanstream<C,Traits>& b) noexcept {a.swap(b);}
template<class C,class Traits> void swap(basic_spanstream<C,Traits>& a,basic_spanstream<C,Traits>& b) noexcept {a.swap(b);}
using ispanstream=basic_ispanstream<char>;
using ospanstream=basic_ospanstream<char>;
using spanstream=basic_spanstream<char>;
using wispanstream=basic_ispanstream<wchar_t>;
using wospanstream=basic_ospanstream<wchar_t>;
using wspanstream=basic_spanstream<wchar_t>;
}
#undef __cpp_lib_spanstream
#define __cpp_lib_spanstream 202106L
