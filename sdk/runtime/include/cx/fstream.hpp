// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_FSTREAM
#include <istream>
#include <cx/stdio_text.hpp>
#include <cx/native_filesystem_path.hpp>
#include <string>
#if defined(__linux__) && defined(__x86_64__) && __has_include(<cx/native_linux_io.hpp>) && __has_include(<sys/stat.h>)
#include <sys/stat.h>
#define CX_FILEBUF_REGULAR_FILES 1
#endif
#else
#include "istream.hpp"
#include "stdio_text.hpp"
#include "filesystem_path.hpp"
#include <string>
#endif
#include <cstdlib>
namespace std {
template<class C,class Traits> class basic_filebuf : public basic_streambuf<C,Traits> {
    static_assert(is_same<C,char>::value&&is_same<Traits,char_traits<char>>::value,
        "self filebuf currently supports char byte streams with standard traits");
    FILE* file_=nullptr;
    ios_base::openmode mode_=0;
    typename Traits::int_type cached_=Traits::eof();
    enum class direction {none,input,output};
    direction direction_=direction::none;
    bool failed_=false;
    bool unbuffered_=false;
    bool direct_=false;
    // A partial read can return a valid prefix and a subsequent error.
    // Deliver those bytes first and report the fault at the next boundary.
    bool read_fault_=false;
    enum : int { block_size=16384 };
    // The base owns only cursors. This object owns one shared allocation
    // for mutually exclusive get and put areas, transferred along with them.
    C* block_=nullptr;
    // fread fills its complete request. Never read ahead on a pipe or
    // character device, where doing so could block an interactive producer.
    bool acquire()noexcept{
        if(block_)return true;
        if(unbuffered_||direct_)return false;
#ifdef CX_FILEBUF_REGULAR_FILES
        struct stat info{};
        if(::fstat(::fileno(file_),&info)==0&&S_ISREG(info.st_mode))
            block_=static_cast<C*>(std::malloc(block_size));
#endif
        direct_=block_==nullptr;
        return block_!=nullptr;
    }
    streamsize available()const noexcept{
        return this->gptr()?this->egptr()-this->gptr():0;
    }
    void discard_input()noexcept{
        this->setg(nullptr,nullptr,nullptr);cached_=Traits::eof();read_fault_=false;
    }
    bool drain()noexcept{
        if(!this->pbase()||this->pptr()==this->pbase())return true;
        const size_t used=static_cast<size_t>(this->pptr()-this->pbase());
        ::clearerr(file_);
        const size_t sent=::fwrite(block_,1,used,file_);
        this->setp(block_,block_+block_size);
        if(sent!=used){
            if(sent)Traits::move(block_,block_+sent,used-sent);
            this->pbump(static_cast<int>(used-sent));failed_=true;return false;
        }
        return true;
    }
    bool has_cache()const noexcept{return !Traits::eq_int_type(cached_,Traits::eof());}
    bool rewind_cache()noexcept{
        const auto unread=available()+(has_cache()?1:0);
        if(unread&&::cx_fseek64(file_,-unread,SEEK_CUR)!=0){failed_=true;return false;}
        discard_input();return true;
    }
    bool input()noexcept{
        if(!file_||!(mode_&ios_base::in)){failed_=true;return false;}
        if(direction_==direction::output){
            if(!drain()||::fflush(file_)!=0){failed_=true;return false;}
            this->setp(nullptr,nullptr);
        }
        direction_=direction::input;failed_=false;return true;
    }
    bool output()noexcept{
        if(!file_||!(mode_&ios_base::out)){failed_=true;return false;}
        if(direction_==direction::input){
            if(!rewind_cache()||::cx_fseek64(file_,0,SEEK_CUR)!=0){failed_=true;return false;}
        }
        direction_=direction::output;failed_=false;return true;
    }
    bool logical_position(long long& position)noexcept{
        if(!drain())return false;
        position=::cx_ftell64(file_);
        const auto unread=available()+(has_cache()?1:0);
        if(position<unread){failed_=true;return false;}
        position-=unread;
        return true;
    }
    void take(basic_filebuf& other)noexcept{
        file_=::cx::detail::streams::replace_value(other.file_,nullptr);mode_=::cx::detail::streams::replace_value(other.mode_,0);
        cached_=::cx::detail::streams::replace_value(other.cached_,Traits::eof());direction_=::cx::detail::streams::replace_value(other.direction_,direction::none);
        failed_=::cx::detail::streams::replace_value(other.failed_,false);
        unbuffered_=::cx::detail::streams::replace_value(other.unbuffered_,false);
        direct_=::cx::detail::streams::replace_value(other.direct_,false);
        read_fault_=::cx::detail::streams::replace_value(other.read_fault_,false);
        block_=::cx::detail::streams::replace_value(other.block_,nullptr);
        other.setg(nullptr,nullptr,nullptr);other.setp(nullptr,nullptr);
    }
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    basic_filebuf()=default;
    basic_filebuf(const basic_filebuf&)=delete;basic_filebuf& operator=(const basic_filebuf&)=delete;
    basic_filebuf(basic_filebuf&& other)noexcept:basic_streambuf<C,Traits>(other){take(other);}
    basic_filebuf& operator=(basic_filebuf&& other)noexcept{
        if(this!=&other){bool close_failed=file_&&close()==nullptr;basic_streambuf<C,Traits>::operator=(other);take(other);failed_=failed_||close_failed;}return *this;
    }
    ~basic_filebuf()override{if(file_)close();}
    bool is_open()const noexcept{return file_!=nullptr;}
    bool __io_failed()const noexcept override{return failed_;}
    basic_filebuf* open(const char* path,ios_base::openmode mode)noexcept{
        if(file_||!path)return nullptr;
        constexpr auto known=ios_base::in|ios_base::out|ios_base::app|ios_base::ate|ios_base::binary|ios_base::trunc|ios_base::noreplace;
        if(mode&~known)return nullptr;
        if(mode&ios_base::app)mode|=ios_base::out;
        const bool reading=(mode&ios_base::in)!=0,writing=(mode&ios_base::out)!=0;
        const bool append=(mode&ios_base::app)!=0,truncate=(mode&ios_base::trunc)!=0,exclusive=(mode&ios_base::noreplace)!=0;
        if((!reading&&!writing)||(truncate&&!writing)||(truncate&&append)||(exclusive&&(!writing||append||(reading&&!truncate))))return nullptr;
        char access[5];size_t used=0;
        access[used++]=append?'a':writing&&(!reading||truncate)?'w':'r';
        if(reading&&writing)access[used++]='+';
        access[used++]='b';if(exclusive)access[used++]='x';access[used]=0;
        FILE* opened=::fopen(path,access);if(!opened){failed_=true;return nullptr;}
        if((mode&ios_base::ate)&&::cx_fseek64(opened,0,SEEK_END)!=0){::fclose(opened);failed_=true;return nullptr;}
        file_=opened;mode_=mode;cached_=Traits::eof();direction_=direction::none;failed_=false;return this;
    }
    basic_filebuf* open(const string& path,ios_base::openmode mode)noexcept{return open(path.c_str(),mode);}
    basic_filebuf* open(const filesystem::path& path,ios_base::openmode mode){
        for(auto unit:path.native())if(unit==0){failed_=true;return nullptr;}
        const auto encoded=path.string();return open(encoded.c_str(),mode);
    }
    basic_filebuf* close()noexcept{
        if(!file_)return nullptr;
        const bool synchronized=sync()==0;
        auto* owned=::cx::detail::streams::replace_value(file_,nullptr);
        const bool closed=::fclose(owned)==0;
        discard_input();this->setp(nullptr,nullptr);
        std::free(block_);block_=nullptr;direct_=false;
        mode_=0;cached_=Traits::eof();direction_=direction::none;failed_=!synchronized||!closed;
        return failed_?nullptr:this;
    }
    void swap(basic_filebuf& other)noexcept{
        basic_streambuf<C,Traits>::swap(other);
        ::cx::detail::streams::swap_value(file_,other.file_);::cx::detail::streams::swap_value(mode_,other.mode_);::cx::detail::streams::swap_value(cached_,other.cached_);
        ::cx::detail::streams::swap_value(direction_,other.direction_);::cx::detail::streams::swap_value(failed_,other.failed_);
        ::cx::detail::streams::swap_value(unbuffered_,other.unbuffered_);
        ::cx::detail::streams::swap_value(direct_,other.direct_);
        ::cx::detail::streams::swap_value(read_fault_,other.read_fault_);
        ::cx::detail::streams::swap_value(block_,other.block_);
    }
protected:
    basic_streambuf<C,Traits>* setbuf(C* buffer,streamsize count)override{
        // pubsetbuf(nullptr, 0) may follow open, before the first transfer.
        if(!buffer&&!count&&direction_==direction::none&&!block_)unbuffered_=true;
        return this;
    }
    int_type underflow()override{
        if(!input())return Traits::eof();
        if(available())return Traits::to_int_type(*this->gptr());
        if(has_cache())return cached_;
        if(read_fault_){read_fault_=false;failed_=true;return Traits::eof();}
        if(acquire()){
            ::clearerr(file_);
            const size_t got=::fread(block_,1,block_size,file_);
            this->setg(block_,block_,block_+got);
            if(!got){failed_=::ferror(file_)!=0;return Traits::eof();}
            read_fault_=::ferror(file_)!=0;
            return Traits::to_int_type(block_[0]);
        }
        ::clearerr(file_);const int value=::fgetc(file_);
        if(value==EOF){failed_=::ferror(file_)!=0;return Traits::eof();}
        cached_=Traits::to_int_type(static_cast<char>(value));return cached_;
    }
    int_type uflow()override{
        const auto value=underflow();
        if(!Traits::eq_int_type(value,Traits::eof())){
            if(available())this->gbump(1);else cached_=Traits::eof();
        }
        return value;
    }
    streamsize xsgetn(C* destination,streamsize count)override{
        if(!input()||count<=0)return 0;
        streamsize done=0;
        if(has_cache()){destination[done++]=Traits::to_char_type(cached_);cached_=Traits::eof();}
        while(done<count){
            const auto left=count-done;
            const auto buffered=available();
            if(buffered){
                const auto used=buffered<left?buffered:left;
                Traits::move(destination+done,this->gptr(),static_cast<size_t>(used));
                this->gbump(static_cast<int>(used));done+=used;continue;
            }
            if(read_fault_){read_fault_=false;failed_=true;break;}
            if(left<block_size&&acquire()){
                if(Traits::eq_int_type(underflow(),Traits::eof()))break;
                continue;
            }
            discard_input();::clearerr(file_);
            done+=static_cast<streamsize>(::fread(destination+done,1,static_cast<size_t>(left),file_));
            failed_=::ferror(file_)!=0;break;
        }
        return done;
    }
    int_type overflow(int_type character=Traits::eof())override{
        if(Traits::eq_int_type(character,Traits::eof()))return sync()==0?Traits::not_eof(character):Traits::eof();
        if(!output())return Traits::eof();
        if(acquire()){
            if(!drain())return Traits::eof();
            this->setp(block_,block_+block_size);
            block_[0]=Traits::to_char_type(character);this->pbump(1);return character;
        }
        ::clearerr(file_);
        if(::fputc(static_cast<unsigned char>(Traits::to_char_type(character)),file_)==EOF){failed_=true;return Traits::eof();}
        return character;
    }
    streamsize xsputn(const C* source,streamsize count)override{
        if(!output()||count<=0)return 0;
        if(count<block_size&&acquire()){
            if(!this->pbase())this->setp(block_,block_+block_size);
            if(this->epptr()-this->pptr()<count&&!drain())return 0;
            Traits::move(this->pptr(),source,static_cast<size_t>(count));
            this->pbump(static_cast<int>(count));return count;
        }
        if(!drain())return 0;
        ::clearerr(file_);const auto done=::fwrite(source,1,static_cast<size_t>(count),file_);
        failed_=done!=static_cast<size_t>(count);return static_cast<streamsize>(done);
    }
    int sync()override{
        if(!file_)return -1;
        if(!drain()||!rewind_cache())return -1;
        if(::fflush(file_)!=0){failed_=true;return -1;}
        return 0;
    }
    streamsize showmanyc()override{return has_cache()?1:0;}
    int_type pbackfail(int_type character=Traits::eof())override{
        if(!input())return Traits::eof();
        long long current;
        if(!logical_position(current)||current<=0)return Traits::eof();
        if(::cx_fseek64(file_,current-1,SEEK_SET)!=0){failed_=true;return Traits::eof();}
        discard_input();
        ::clearerr(file_);const int previous=::fgetc(file_);
        if(previous==EOF){failed_=::ferror(file_)!=0;(void)::cx_fseek64(file_,current,SEEK_SET);cached_=Traits::eof();return Traits::eof();}
        const auto saved=Traits::to_int_type(static_cast<char>(previous));
        if(!Traits::eq_int_type(character,Traits::eof())&&!Traits::eq_int_type(saved,character)){
            (void)::cx_fseek64(file_,current,SEEK_SET);cached_=Traits::eof();return Traits::eof();
        }
        cached_=saved;return Traits::eq_int_type(character,Traits::eof())?Traits::not_eof(character):character;
    }
    pos_type seekoff(off_type offset,ios_base::seekdir way,ios_base::openmode)override{
        if(!file_)return pos_type(off_type(-1));
        if(!drain())return pos_type(off_type(-1));
        long long adjusted=static_cast<long long>(offset);
        int origin;
        if(way==ios_base::beg)origin=SEEK_SET;
        else if(way==ios_base::end)origin=SEEK_END;
        else if(way==ios_base::cur){
            long long current;if(!logical_position(current))return pos_type(off_type(-1));
            if(!offset)return pos_type(static_cast<off_type>(current));
            if((adjusted>0&&current>numeric_limits<long long>::max()-adjusted)
                ||(adjusted<0&&current<numeric_limits<long long>::min()-adjusted))return pos_type(off_type(-1));
            adjusted+=current;origin=SEEK_SET;
        }else return pos_type(off_type(-1));
        if(::cx_fseek64(file_,adjusted,origin)!=0){failed_=true;return pos_type(off_type(-1));}
        discard_input();this->setp(nullptr,nullptr);
        direction_=direction::none;failed_=false;::clearerr(file_);
        const auto position=::cx_ftell64(file_);if(position<0){failed_=true;return pos_type(off_type(-1));}
        return pos_type(static_cast<off_type>(position));
    }
    pos_type seekpos(pos_type position,ios_base::openmode mode)override{return seekoff(static_cast<off_type>(position),ios_base::beg,mode);}
};
template<class C,class Traits>void swap(basic_filebuf<C,Traits>& a,basic_filebuf<C,Traits>& b)noexcept{a.swap(b);}
}
#undef CX_FILEBUF_REGULAR_FILES
namespace cx::detail::streams {
template<class Base,class C,class Traits,unsigned Required,unsigned Default=Required>
class file_stream:public Base {
    std::basic_filebuf<C,Traits> buffer_;
    void attach()noexcept{std::basic_ios<C,Traits>::set_rdbuf(&buffer_);}
    void move_state(file_stream& other)noexcept{
        std::basic_ios<C,Traits>::move(other);
        if constexpr(std::is_base_of<std::basic_istream<C,Traits>,Base>::value)std::basic_istream<C,Traits>::__take_count(other);
    }
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    file_stream():Base(nullptr){this->init(&buffer_);}
    explicit file_stream(const char* path,std::ios_base::openmode mode=Default):file_stream(){open(path,mode);}
    explicit file_stream(const std::string& path,std::ios_base::openmode mode=Default):file_stream(path.c_str(),mode){}
    explicit file_stream(const std::filesystem::path& path,std::ios_base::openmode mode=Default):file_stream(){open(path,mode);}
    file_stream(file_stream&& other)noexcept:Base(nullptr),buffer_(std::move(other.buffer_)){move_state(other);attach();}
    file_stream& operator=(file_stream&& other)noexcept{
        if(this!=&other){buffer_=std::move(other.buffer_);move_state(other);attach();if(buffer_.__io_failed())this->setstate(std::ios_base::badbit);}return *this;
    }
    file_stream(const file_stream&)=delete;file_stream& operator=(const file_stream&)=delete;
    std::basic_filebuf<C,Traits>* rdbuf()const noexcept{return const_cast<std::basic_filebuf<C,Traits>*>(&buffer_);}
    bool is_open()const noexcept{return buffer_.is_open();}
    void open(const char* path,std::ios_base::openmode mode=Default){if(buffer_.open(path,mode|Required))this->clear();else this->setstate(std::ios_base::failbit);}
    void open(const std::string& path,std::ios_base::openmode mode=Default){open(path.c_str(),mode);}
    void open(const std::filesystem::path& path,std::ios_base::openmode mode=Default){if(buffer_.open(path,mode|Required))this->clear();else this->setstate(std::ios_base::failbit);}
    void close(){if(!buffer_.close())this->setstate(std::ios_base::failbit);}
    void swap(file_stream& other)noexcept{
        buffer_.swap(other.buffer_);std::basic_ios<C,Traits>::swap(other);
        if constexpr(std::is_base_of<std::basic_istream<C,Traits>,Base>::value)std::basic_istream<C,Traits>::__swap_count(other);
    }
};
}
namespace std {
template<class C,class Traits>class basic_ifstream:public cx::detail::streams::file_stream<basic_istream<C,Traits>,C,Traits,ios_base::in>{
    using base=cx::detail::streams::file_stream<basic_istream<C,Traits>,C,Traits,ios_base::in>;
public:
    using base::base;basic_ifstream()=default;
    basic_ifstream(basic_ifstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_ifstream& operator=(basic_ifstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_ifstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits>class basic_ofstream:public cx::detail::streams::file_stream<basic_ostream<C,Traits>,C,Traits,ios_base::out>{
    using base=cx::detail::streams::file_stream<basic_ostream<C,Traits>,C,Traits,ios_base::out>;
public:
    using base::base;basic_ofstream()=default;
    basic_ofstream(basic_ofstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_ofstream& operator=(basic_ofstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_ofstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits>class basic_fstream:public cx::detail::streams::file_stream<basic_iostream<C,Traits>,C,Traits,0,ios_base::in|ios_base::out>{
    using base=cx::detail::streams::file_stream<basic_iostream<C,Traits>,C,Traits,0,ios_base::in|ios_base::out>;
public:
    using base::base;basic_fstream()=default;
    basic_fstream(basic_fstream&& other)noexcept:basic_ios<C,Traits>(),base(std::move(other)){}
    basic_fstream& operator=(basic_fstream&& other)noexcept{base::operator=(std::move(other));return *this;}
    void swap(basic_fstream& other)noexcept{base::swap(other);}
};
template<class C,class Traits>void swap(basic_ifstream<C,Traits>& a,basic_ifstream<C,Traits>& b)noexcept{a.swap(b);}
template<class C,class Traits>void swap(basic_ofstream<C,Traits>& a,basic_ofstream<C,Traits>& b)noexcept{a.swap(b);}
template<class C,class Traits>void swap(basic_fstream<C,Traits>& a,basic_fstream<C,Traits>& b)noexcept{a.swap(b);}
}
