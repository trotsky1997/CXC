// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "istream.hpp"
#include "stdio_text.hpp"
#include "filesystem_path.hpp"
#include <string>
namespace std {
template<class C,class Traits> class basic_filebuf : public basic_streambuf<C,Traits> {
    static_assert(is_same_v<C,char>&&is_same_v<Traits,char_traits<char>>,
        "self filebuf currently supports char byte streams with standard traits");
    FILE* file_=nullptr;
    ios_base::openmode mode_=0;
    typename Traits::int_type cached_=Traits::eof();
    enum class direction {none,input,output};
    direction direction_=direction::none;
    bool failed_=false;
    bool has_cache()const noexcept{return !Traits::eq_int_type(cached_,Traits::eof());}
    bool rewind_cache()noexcept{
        if(!has_cache())return true;
        if(::cx_fseek64(file_,-1,SEEK_CUR)!=0){failed_=true;return false;}
        cached_=Traits::eof();return true;
    }
    bool input()noexcept{
        if(!file_||!(mode_&ios_base::in)){failed_=true;return false;}
        if(direction_==direction::output&&::fflush(file_)!=0){failed_=true;return false;}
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
        position=::cx_ftell64(file_);
        if(position<0){failed_=true;return false;}
        if(has_cache()){if(!position){failed_=true;return false;}--position;}
        return true;
    }
    void take(basic_filebuf& other)noexcept{
        file_=std::exchange(other.file_,nullptr);mode_=std::exchange(other.mode_,0);
        cached_=std::exchange(other.cached_,Traits::eof());direction_=std::exchange(other.direction_,direction::none);
        failed_=std::exchange(other.failed_,false);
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
        auto* owned=std::exchange(file_,nullptr);
        const bool closed=::fclose(owned)==0;
        mode_=0;cached_=Traits::eof();direction_=direction::none;failed_=!synchronized||!closed;
        return failed_?nullptr:this;
    }
    void swap(basic_filebuf& other)noexcept{
        basic_streambuf<C,Traits>::swap(other);
        std::swap(file_,other.file_);std::swap(mode_,other.mode_);std::swap(cached_,other.cached_);
        std::swap(direction_,other.direction_);std::swap(failed_,other.failed_);
    }
protected:
    int_type underflow()override{
        if(!input())return Traits::eof();
        if(has_cache())return cached_;
        ::clearerr(file_);const int value=::fgetc(file_);
        if(value==EOF){failed_=::ferror(file_)!=0;return Traits::eof();}
        cached_=Traits::to_int_type(static_cast<char>(value));return cached_;
    }
    int_type uflow()override{const auto value=underflow();if(!Traits::eq_int_type(value,Traits::eof()))cached_=Traits::eof();return value;}
    streamsize xsgetn(C* destination,streamsize count)override{
        if(!input()||count<=0)return 0;
        streamsize done=0;
        if(has_cache()){destination[done++]=Traits::to_char_type(cached_);cached_=Traits::eof();}
        if(done<count){::clearerr(file_);done+=static_cast<streamsize>(::fread(destination+done,1,static_cast<size_t>(count-done),file_));failed_=::ferror(file_)!=0;}
        return done;
    }
    int_type overflow(int_type character=Traits::eof())override{
        if(Traits::eq_int_type(character,Traits::eof()))return sync()==0?Traits::not_eof(character):Traits::eof();
        if(!output())return Traits::eof();
        ::clearerr(file_);
        if(::fputc(static_cast<unsigned char>(Traits::to_char_type(character)),file_)==EOF){failed_=true;return Traits::eof();}
        return character;
    }
    streamsize xsputn(const C* source,streamsize count)override{
        if(!output()||count<=0)return 0;
        ::clearerr(file_);const auto done=::fwrite(source,1,static_cast<size_t>(count),file_);
        failed_=done!=static_cast<size_t>(count);return static_cast<streamsize>(done);
    }
    int sync()override{
        if(!file_)return -1;
        if(!rewind_cache())return -1;
        if(::fflush(file_)!=0){failed_=true;return -1;}
        return 0;
    }
    streamsize showmanyc()override{return has_cache()?1:0;}
    int_type pbackfail(int_type character=Traits::eof())override{
        if(!input())return Traits::eof();
        long long current;
        if(!logical_position(current)||current<=0)return Traits::eof();
        if(::cx_fseek64(file_,current-1,SEEK_SET)!=0){failed_=true;return Traits::eof();}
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
        cached_=Traits::eof();direction_=direction::none;failed_=false;::clearerr(file_);
        const auto position=::cx_ftell64(file_);if(position<0){failed_=true;return pos_type(off_type(-1));}
        return pos_type(static_cast<off_type>(position));
    }
    pos_type seekpos(pos_type position,ios_base::openmode mode)override{return seekoff(static_cast<off_type>(position),ios_base::beg,mode);}
};
template<class C,class Traits>void swap(basic_filebuf<C,Traits>& a,basic_filebuf<C,Traits>& b)noexcept{a.swap(b);}
}
namespace cx::detail::streams {
template<class Base,class C,class Traits,unsigned Required,unsigned Default=Required>
class file_stream:public Base {
    std::basic_filebuf<C,Traits> buffer_;
    void attach()noexcept{std::basic_ios<C,Traits>::set_rdbuf(&buffer_);}
    void move_state(file_stream& other)noexcept{
        std::basic_ios<C,Traits>::move(other);
        if constexpr(std::is_base_of_v<std::basic_istream<C,Traits>,Base>)std::basic_istream<C,Traits>::__take_count(other);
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
        if constexpr(std::is_base_of_v<std::basic_istream<C,Traits>,Base>)std::basic_istream<C,Traits>::__swap_count(other);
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
