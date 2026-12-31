// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/syncstream.hpp is freestanding. Use <syncstream> when hosted."
#endif
#ifndef _GLIBCXX_SYNCSTREAM
#define _GLIBCXX_SYNCSTREAM 1
#ifdef CX_NATIVE_SELECTED_SYNCSTREAM
#include <ostream>
#include <vector>
#else
#include "ostream.hpp"
#include <unordered_map>
#endif
#include <memory>
#include <mutex>

namespace cx::detail::streams {
#ifdef CX_NATIVE_SELECTED_SYNCSTREAM
// The selected memory profile has strong ownership. Keep one registry
// reference per live buffer, retired under the same lock as acquisition.
template<class C,class Traits>struct sync_registry {
    struct entry {
        std::basic_streambuf<C,Traits>* wrapped;
        std::shared_ptr<std::mutex> gate;
    };
    std::mutex mutex;
    std::vector<entry> gates;
};
template<class C,class Traits>sync_registry<C,Traits>& output_registry(){
    static sync_registry<C,Traits> registry;
    return registry;
}
template<class C,class Traits>std::shared_ptr<std::mutex> acquire_output_gate(std::basic_streambuf<C,Traits>* wrapped){
    if(!wrapped)return {};
    auto& registry=output_registry<C,Traits>();
    std::lock_guard<std::mutex> lock(registry.mutex);
    for(auto& row:registry.gates)if(row.wrapped==wrapped)return row.gate;
    auto gate=std::make_shared<std::mutex>();
    registry.gates.push_back(typename sync_registry<C,Traits>::entry{wrapped,gate});
    return gate;
}
template<class C,class Traits>void release_output_gate(std::basic_streambuf<C,Traits>* wrapped,std::shared_ptr<std::mutex>& gate)noexcept{
    if(!gate)return;
    auto& registry=output_registry<C,Traits>();
    std::lock_guard<std::mutex> lock(registry.mutex);
    gate.reset();
    for(auto i=registry.gates.begin();i!=registry.gates.end();++i)if(i->wrapped==wrapped){
        if(i->gate.use_count()==1)registry.gates.erase(i);
        break;
    }
}
#else
template<class C,class Traits>struct sync_registry {
    std::mutex mutex;
    std::unordered_map<std::basic_streambuf<C,Traits>*,std::weak_ptr<std::mutex>> gates;
};
template<class C,class Traits>sync_registry<C,Traits>& output_registry(){static sync_registry<C,Traits> registry;return registry;}
template<class C,class Traits>std::shared_ptr<std::mutex> acquire_output_gate(std::basic_streambuf<C,Traits>* wrapped){
    if(!wrapped)return {};
    auto& registry=output_registry<C,Traits>();std::lock_guard lock(registry.mutex);
    auto found=registry.gates.find(wrapped);
    if(found!=registry.gates.end())if(auto gate=found->second.lock())return gate;
    auto gate=std::make_shared<std::mutex>();
    registry.gates.insert_or_assign(wrapped,std::weak_ptr<std::mutex>(gate));return gate;
}
template<class C,class Traits>void release_output_gate(std::basic_streambuf<C,Traits>* wrapped,std::shared_ptr<std::mutex>& gate)noexcept{
    if(!gate)return;
    {
        auto& registry=output_registry<C,Traits>();std::lock_guard lock(registry.mutex);
        if(gate.use_count()==1)registry.gates.erase(wrapped);
    }
    gate.reset();
}
#endif
}
namespace std {
template<class C,class Traits,class Alloc>class basic_syncbuf:public basic_streambuf<C,Traits>{
    basic_string<C,Traits,Alloc> pending_;
    basic_streambuf<C,Traits>* wrapped_=nullptr;
    shared_ptr<mutex> gate_;
    bool flush_pending_=false,emit_on_sync_=false,failed_=false;
    bool transfer(){
        if(!wrapped_||!gate_){failed_=true;return false;}
        lock_guard<mutex> lock(*gate_);
        const auto requested=pending_.size();
        if(requested){
            const auto sent=wrapped_->sputn(pending_.data(),static_cast<streamsize>(requested));
            if(sent<0||static_cast<size_t>(sent)>requested){failed_=true;return false;}
            if(sent)pending_.erase(0,static_cast<size_t>(sent));
            if(static_cast<size_t>(sent)!=requested){failed_=true;return false;}
        }
        if(flush_pending_){
            if(wrapped_->pubsync()!=0){failed_=true;return false;}
            flush_pending_=false;
        }
        failed_=false;return true;
    }
    void release()noexcept{cx::detail::streams::release_output_gate(wrapped_,gate_);wrapped_=nullptr;}
    void take(basic_syncbuf& other)noexcept{
        pending_=std::move(other.pending_);wrapped_=std::exchange(other.wrapped_,nullptr);gate_=std::move(other.gate_);
        flush_pending_=std::exchange(other.flush_pending_,false);emit_on_sync_=std::exchange(other.emit_on_sync_,false);
        failed_=std::exchange(other.failed_,false);
    }
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    using allocator_type=Alloc;using streambuf_type=basic_streambuf<C,Traits>;
    explicit basic_syncbuf(streambuf_type* wrapped=nullptr,const Alloc& allocator=Alloc())
        :pending_(allocator),wrapped_(wrapped),gate_(cx::detail::streams::acquire_output_gate(wrapped)){}
    basic_syncbuf(basic_syncbuf&& other)noexcept:basic_streambuf<C,Traits>(other){take(other);}
    basic_syncbuf& operator=(basic_syncbuf&& other)noexcept{
        if(this!=&other){
            const bool previous_ok=pending_.empty()&&!flush_pending_?true:emit();
            release();basic_streambuf<C,Traits>::operator=(other);take(other);failed_=failed_||!previous_ok;
        }return *this;
    }
    basic_syncbuf(const basic_syncbuf&)=delete;basic_syncbuf& operator=(const basic_syncbuf&)=delete;
    ~basic_syncbuf()override{(void)emit();release();}
    bool emit(){
#if defined(__cpp_exceptions)
        try{return transfer();}catch(...){failed_=true;return false;}
#else
        return transfer();
#endif
    }
    streambuf_type* get_wrapped()const noexcept{return wrapped_;}
    allocator_type get_allocator()const noexcept{return pending_.get_allocator();}
    void set_emit_on_sync(bool value)noexcept{emit_on_sync_=value;}
    bool __io_failed()const noexcept override{return failed_;}
    void __set_emit_on_sync(bool value)noexcept override{set_emit_on_sync(value);}
    bool __emit_sync()override{return emit();}
    void swap(basic_syncbuf& other)noexcept{
        basic_streambuf<C,Traits>::swap(other);
        pending_.swap(other.pending_);std::swap(wrapped_,other.wrapped_);gate_.swap(other.gate_);
        std::swap(flush_pending_,other.flush_pending_);std::swap(emit_on_sync_,other.emit_on_sync_);std::swap(failed_,other.failed_);
    }
protected:
    int_type overflow(int_type character=Traits::eof())override{
        if(Traits::eq_int_type(character,Traits::eof()))return Traits::not_eof(character);
        if(pending_.size()==pending_.max_size()){failed_=true;return Traits::eof();}
        pending_.push_back(Traits::to_char_type(character));return character;
    }
    streamsize xsputn(const C* source,streamsize count)override{
        if(count<=0)return 0;
        if(static_cast<size_t>(count)>pending_.max_size()-pending_.size()){failed_=true;return 0;}
        pending_.append(source,static_cast<size_t>(count));return count;
    }
    int sync()override{flush_pending_=true;return emit_on_sync_&&!emit()?-1:0;}
};
template<class C,class Traits,class Alloc>void swap(basic_syncbuf<C,Traits,Alloc>& a,basic_syncbuf<C,Traits,Alloc>& b)noexcept{a.swap(b);}

template<class C,class Traits,class Alloc>class basic_osyncstream:public basic_ostream<C,Traits>{
    basic_syncbuf<C,Traits,Alloc> buffer_;
    void attach()noexcept{basic_ios<C,Traits>::set_rdbuf(&buffer_);}
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    using allocator_type=Alloc;using streambuf_type=basic_streambuf<C,Traits>;using syncbuf_type=basic_syncbuf<C,Traits,Alloc>;
    explicit basic_osyncstream(streambuf_type* wrapped,const Alloc& allocator=Alloc())
        :basic_ostream<C,Traits>(nullptr),buffer_(wrapped,allocator){this->init(&buffer_);}
    explicit basic_osyncstream(basic_ostream<C,Traits>& wrapped,const Alloc& allocator=Alloc())
        :basic_osyncstream(wrapped.rdbuf(),allocator){}
    basic_osyncstream(basic_osyncstream&& other)noexcept:basic_ios<C,Traits>(),basic_ostream<C,Traits>(nullptr),buffer_(std::move(other.buffer_)){
        basic_ios<C,Traits>::move(other);attach();
    }
    basic_osyncstream& operator=(basic_osyncstream&& other)noexcept{
        if(this!=&other){buffer_=std::move(other.buffer_);basic_ios<C,Traits>::move(other);attach();if(buffer_.__io_failed())this->setstate(ios_base::badbit);}return *this;
    }
    basic_osyncstream(const basic_osyncstream&)=delete;basic_osyncstream& operator=(const basic_osyncstream&)=delete;
    ~basic_osyncstream()override=default;
    syncbuf_type* rdbuf()const noexcept{return const_cast<syncbuf_type*>(&buffer_);}
    streambuf_type* get_wrapped()const noexcept{return buffer_.get_wrapped();}
    void emit(){if(!buffer_.emit())this->setstate(ios_base::failbit);}
    void swap(basic_osyncstream& other)noexcept{buffer_.swap(other.buffer_);basic_ios<C,Traits>::swap(other);}
};
#ifdef CX_NATIVE_SELECTED_SYNCSTREAM
// Forward insertion on temporary synchronized streams without losing
// ownership of their buffer before the end of the full expression.
template<class C,class Traits,class Alloc,class T>
requires requires(basic_ostream<C,Traits>& stream,const T& value){stream << value;}
basic_osyncstream<C,Traits,Alloc>&& operator<<(basic_osyncstream<C,Traits,Alloc>&& stream,const T& value){
    static_cast<basic_ostream<C,Traits>&>(stream) << value;
    return std::move(stream);
}
#endif
template<class C,class Traits,class Alloc>void swap(basic_osyncstream<C,Traits,Alloc>& a,basic_osyncstream<C,Traits,Alloc>& b)noexcept{a.swap(b);}
template<class C,class Traits>basic_ostream<C,Traits>& emit_on_flush(basic_ostream<C,Traits>& stream){if(stream.rdbuf())stream.rdbuf()->__set_emit_on_sync(true);return stream;}
template<class C,class Traits>basic_ostream<C,Traits>& noemit_on_flush(basic_ostream<C,Traits>& stream){if(stream.rdbuf())stream.rdbuf()->__set_emit_on_sync(false);return stream;}
template<class C,class Traits>basic_ostream<C,Traits>& flush_emit(basic_ostream<C,Traits>& stream){
    stream.flush();if(stream.rdbuf()&&!stream.rdbuf()->__emit_sync())stream.setstate(ios_base::badbit);return stream;
}
}
#endif
