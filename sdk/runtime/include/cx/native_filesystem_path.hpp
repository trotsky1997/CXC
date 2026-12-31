// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected Native filesystem path requires freestanding Linux x64"
#endif
#include <string>
#include <string_view>
#include <stdexcept>
#include <iterator>
#include <compare>
#include <utility>

namespace std::filesystem {
// Finite owning Linux char path. Lexical values may include counted NUL;
// the selected physical filesystem ABI rejects it. No wide/locale facade.
class path {
public:
    using value_type=char;
    using string_type=std::string;
    static constexpr char preferred_separator='/';
    enum format {native_format,generic_format,auto_format};
    class iterator;
    using const_iterator=iterator;
private:
    string_type value_;
    static void append_bytes(string_type& s,const char* text,size_t count){
        if(!cx::rt::native_char_string_access::try_append_bytes(s,text,count))throw bad_alloc{};
    }
    static path from_bytes(const char* text,size_t count){
        path result;append_bytes(result.value_,text,count);return result;
    }
    size_t relative_start()const noexcept {
        size_t i=0;while(i<value_.size()&&value_[i]=='/')++i;return i;
    }
    size_t filename_start()const noexcept {
        size_t i=value_.size();while(i&&value_[i-1]!='/')--i;return i;
    }
    // Private non-owning cursor: no allocations for compare/lexical scans.
    struct cursor {
        const path* owner;
        size_t begin=0,end=0;
        int kind=3; // root0, filename1, trailing2, end3
        explicit cursor(const path* p,bool at_end=false)noexcept:owner(p){
            if(at_end||!p||p->empty())return;
            if(p->is_absolute()){kind=0;begin=0;end=1;}else part(0);
        }
        void part(size_t first)noexcept{
            begin=first;end=first;
            if(first==owner->value_.size()){kind=3;return;}
            while(end<owner->value_.size()&&owner->value_[end]!='/')++end;
            kind=1;
        }
        void next()noexcept {
            if(kind==0){part(owner->relative_start());return;}
            if(kind==2||kind==3){kind=3;return;}
            if(end==owner->value_.size()){kind=3;return;}
            size_t i=end;while(i<owner->value_.size()&&owner->value_[i]=='/')++i;
            if(i==owner->value_.size()){begin=end=i;kind=2;return;}
            part(i);
        }
        bool previous()noexcept{
            if(!owner||owner->empty()||kind==0)return false;
            size_t pos=kind==3?owner->value_.size():begin;
            const size_t root=owner->relative_start();
            if(kind==3&&pos>root&&owner->value_[pos-1]=='/'){
                begin=end=pos;kind=2;return true;
            }
            while(pos>root&&owner->value_[pos-1]=='/')--pos;
            if(pos==root){
                if(!owner->is_absolute())return false;
                begin=0;end=1;kind=0;return true;
            }
            end=pos;while(pos>root&&owner->value_[pos-1]!='/')--pos;
            begin=pos;kind=1;return true;
        }
        const char* data()const noexcept{return owner->value_.data()+begin;}
        size_t size()const noexcept{return end-begin;}
        bool dot()const noexcept{return kind==1&&size()==1&&data()[0]=='.';}
        bool dotdot()const noexcept{return kind==1&&size()==2&&data()[0]=='.'&&data()[1]=='.';}
        int compare(const cursor& b)const noexcept{
            const size_t n=size()<b.size()?size():b.size();
            const int sign=char_traits<char>::compare(data(),b.data(),n);
            if(sign)return sign<0?-1:1;
            return size()<b.size()?-1:size()>b.size()?1:0;
        }
        bool same(const cursor& b)const noexcept{
            return owner==b.owner&&kind==b.kind&&(kind!=1||begin==b.begin);
        }
    };
    void join_bytes(const char* text,size_t count){
        if(!empty()&&has_filename())append_bytes(value_,"/",1);
        append_bytes(value_,text,count);
    }
public:
    path()noexcept=default;
    path(const path&)=default;
    path(path&&)noexcept=default;
    path& operator=(const path&)=default;
    path& operator=(path&&)noexcept=default;
    path(const string_type& value,format=auto_format):value_(value){}
    path(string_type&& value,format=auto_format)noexcept:value_(std::move(value)){}
    path(const char* value,format=auto_format){
        if(!value)throw invalid_argument("null filesystem path");
        append_bytes(value_,value,char_traits<char>::length(value));
    }
    path(string_view value,format=auto_format){append_bytes(value_,value.data(),value.size());}
#if __cplusplus >= 202002L
    // Linux paths retain their byte spelling. The native char representation
    // may be observed directly through char, including counted NULs.
    path(const std::u8string& value,format=auto_format){
        append_bytes(value_,reinterpret_cast<const char*>(value.data()),value.size());
    }
    path(const char8_t* value,format=auto_format){
        if(!value)throw invalid_argument("null filesystem path");
        append_bytes(value_,reinterpret_cast<const char*>(value),char_traits<char8_t>::length(value));
    }
    std::u8string u8string()const{return std::u8string(value_.begin(),value_.end());}
    std::u8string generic_u8string()const{
        const auto generic=generic_string();
        return std::u8string(generic.begin(),generic.end());
    }
#else
    string_type u8string()const{return string();}
    string_type generic_u8string()const{return generic_string();}
#endif
    path& operator=(const char* value){path staged(value);swap(staged);return *this;}
    path& operator=(const string_type& value){path staged(value);swap(staged);return *this;}
    path& operator=(string_type&& value)noexcept{value_=std::move(value);return *this;}
    const string_type& native()const noexcept{return value_;}
    const char* c_str()const noexcept{return value_.c_str();}
    operator string_type()const{return value_;}
    string_type string()const{return value_;}
    string_type generic_string()const{
        string_type out;size_t pos=0;
        while(pos<value_.size()){
            size_t end=pos;
            if(value_[pos]=='/'){
                while(end<value_.size()&&value_[end]=='/')++end;
                append_bytes(out,"/",1);
            }else{
                while(end<value_.size()&&value_[end]!='/')++end;
                append_bytes(out,value_.data()+pos,end-pos);
            }
            pos=end;
        }
        return out;
    }
    bool empty()const noexcept{return value_.empty();}
    void clear()noexcept{value_.clear();}
    void swap(path& other)noexcept{value_.swap(other.value_);}
    path& make_preferred()noexcept{return *this;}
    bool has_root_name()const noexcept{return false;}
    bool has_root_directory()const noexcept{return !empty()&&value_[0]=='/';}
    bool has_root_path()const noexcept{return has_root_directory();}
    bool is_absolute()const noexcept{return has_root_directory();}
    bool is_relative()const noexcept{return !is_absolute();}
    bool has_relative_path()const noexcept{return relative_start()<value_.size();}
    bool has_filename()const noexcept{return filename_start()<value_.size();}
    path root_name()const{return {};}
    path root_directory()const{return is_absolute()?path("/"):path();}
    path root_path()const{return root_directory();}
    path relative_path()const{size_t n=relative_start();return from_bytes(value_.data()+n,value_.size()-n);}
    path filename()const{size_t n=filename_start();return from_bytes(value_.data()+n,value_.size()-n);}
    path parent_path()const{
        if(empty())return {};
        const size_t root=relative_start();
        if(root==value_.size())return *this;
        size_t end=filename_start();
        while(end>root&&value_[end-1]=='/')--end;
        return from_bytes(value_.data(),end);
    }
    bool has_parent_path()const{return !parent_path().empty();}
    path extension()const{
        const size_t first=filename_start(),n=value_.size()-first;
        if(!n||(n==1&&value_[first]=='.')||(n==2&&value_[first]=='.'&&value_[first+1]=='.'))return {};
        for(size_t i=value_.size();i>first+1;--i)
            if(value_[i-1]=='.')return from_bytes(value_.data()+i-1,value_.size()-i+1);
        return {};
    }
    path stem()const{
        const size_t first=filename_start();const path ext=extension();
        return from_bytes(value_.data()+first,value_.size()-first-ext.value_.size());
    }
    bool has_stem()const{return !stem().empty();}
    bool has_extension()const{return !extension().empty();}
    path& operator/=(const path& other){
        if(other.is_absolute()){if(this!=&other)*this=other;return *this;}
        path staged(*this);staged.join_bytes(other.value_.data(),other.value_.size());
        swap(staged);return *this;
    }
    path& operator+=(const path& other){
        path staged(*this);append_bytes(staged.value_,other.value_.data(),other.value_.size());
        swap(staged);return *this;
    }
    path& operator+=(char value){append_bytes(value_,&value,1);return *this;}
    path& remove_filename(){value_.resize(filename_start());return *this;}
    path& replace_filename(const path& replacement){
        path staged(*this);staged.remove_filename();staged/=replacement;swap(staged);return *this;
    }
    path& replace_extension(const path& replacement={}){
        path staged(*this);const auto suffix=extension();
        staged.value_.resize(staged.value_.size()-suffix.value_.size());
        if(!replacement.empty()){
            if(replacement.value_[0]!='.')append_bytes(staged.value_,".",1);
            append_bytes(staged.value_,replacement.value_.data(),replacement.value_.size());
        }
        swap(staged);return *this;
    }
    int compare(const path& other)const noexcept{
        if(is_absolute()!=other.is_absolute())return is_absolute()?1:-1;
        cursor a(this),b(&other);
        while(a.kind!=3&&b.kind!=3){const int sign=a.compare(b);if(sign)return sign;a.next();b.next();}
        return a.kind==3?(b.kind==3?0:-1):1;
    }
    path lexically_normal()const{
        if(empty())return {};
        path output;if(is_absolute())append_bytes(output.value_,"/",1);
        bool trailing=value_[value_.size()-1]=='/';
        cursor part(this);if(part.kind==0)part.next();
        while(part.kind==1){
            cursor next=part;next.next();const bool last=next.kind!=1;
            if(part.dot()){if(last)trailing=true;}
            else if(part.dotdot()){
                const size_t first=output.filename_start(),size=output.value_.size()-first;
                const bool parent=size==2&&output.value_[first]=='.'&&output.value_[first+1]=='.';
                if(size&&!parent){
                    size_t keep=first,root=output.relative_start();
                    while(keep>root&&output.value_[keep-1]=='/')--keep;
                    output.value_.resize(keep);if(last)trailing=true;
                }else if(!is_absolute())output.join_bytes("..",2);
            }else output.join_bytes(part.data(),part.size());
            part=next;
        }
        if(output.empty())return path(".");
        const size_t first=output.filename_start(),size=output.value_.size()-first;
        const bool parent=size==2&&output.value_[first]=='.'&&output.value_[first+1]=='.';
        if(trailing&&size&&!parent)append_bytes(output.value_,"/",1);
        return output;
    }
    path lexically_relative(const path& base)const{
        if(is_absolute()!=base.is_absolute())return {};
        cursor a(this),b(&base);
        while(a.kind!=3&&b.kind!=3&&a.compare(b)==0){a.next();b.next();}
        if(a.kind==3&&b.kind==3)return path(".");
        ptrdiff_t parents=0;
        while(b.kind!=3){
            if(b.dotdot())--parents;
            else if(b.kind==1&&!b.dot())++parents;
            b.next();
        }
        if(parents<0)return {};
        path result;
        while(parents>0){result.join_bytes("..",2);--parents;}
        while(a.kind!=3){result.join_bytes(a.data(),a.size());a.next();}
        return result.empty()?path("."):std::move(result);
    }
    path lexically_proximate(const path& base)const{path p=lexically_relative(base);return p.empty()?*this:std::move(p);}
    iterator begin()const;
    iterator end()const;
    friend path operator/(path left,const path& right){left/=right;return left;}
    friend bool operator==(const path& a,const path& b)noexcept{return a.compare(b)==0;}
    friend strong_ordering operator<=>(const path& a,const path& b)noexcept{
        const int result=a.compare(b);
        if(result<0)return strong_ordering::less;
        if(result>0)return strong_ordering::greater;
        return strong_ordering::equal;
    }
};
class path::iterator {
    cursor current_;
    path element_;
    friend class path;
    explicit iterator(const path* owner,bool end):current_(owner,end){materialize();}
    void materialize(){
        if(current_.kind==3)element_.clear();
        else element_=from_bytes(current_.data(),current_.size());
    }
public:
    using value_type=path;using difference_type=ptrdiff_t;
    using reference=const path&;using pointer=const path*;
    using iterator_category=bidirectional_iterator_tag;
    iterator()noexcept:current_(nullptr,true){}
    reference operator*()const noexcept{return element_;}
    pointer operator->()const noexcept{return &element_;}
    iterator& operator++(){current_.next();materialize();return *this;}
    iterator operator++(int){auto old=*this;++*this;return old;}
    iterator& operator--(){if(!current_.previous())__builtin_trap();materialize();return *this;}
    iterator operator--(int){auto old=*this;--*this;return old;}
    friend bool operator==(const iterator& a,const iterator& b)noexcept{return a.current_.same(b.current_);}
};
inline path::iterator path::begin()const{return iterator(this,false);}
inline path::iterator path::end()const{return iterator(this,true);}
inline void swap(path& a,path& b)noexcept{a.swap(b);}
inline path u8path(const char* value){return path(value);}
inline path u8path(const std::string& value){return path(value);}
inline path u8path(std::string_view value){return path(value);}
inline path u8path(const char* first,const char* last){return path(std::string(first,last));}
#if __cplusplus >= 202002L
inline path u8path(const char8_t* value){return path(value);}
inline path u8path(const std::u8string& value){return path(value);}
inline path u8path(const char8_t* first,const char8_t* last){return path(std::u8string(first,last));}
#endif
}
