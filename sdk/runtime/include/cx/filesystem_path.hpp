// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/filesystem_path.hpp requires the freestanding SDK"
#endif
#include "system_error.hpp"
#include "utf8.hpp"
#include "filesystem_native.hpp"
#include <iterator>
#include <utility>

namespace cx::detail::fs {
template<class C> inline constexpr bool character = std::is_same_v<C,char> || std::is_same_v<C,wchar_t> ||
    std::is_same_v<C,char8_t> || std::is_same_v<C,char16_t> || std::is_same_v<C,char32_t>;
[[noreturn]] inline void encoding_error() {
#if defined(__cpp_exceptions)
    throw std::system_error(CX_EILSEQ,std::system_category(),"filesystem path encoding");
#else
    std::terminate();
#endif
}
inline void append_utf8(std::string& result,unsigned value) {
    if(value>0x10ffff || (value>=0xd800 && value<=0xdfff))encoding_error();
    if(value<0x80)result.push_back(static_cast<char>(value));
    else if(value<0x800){result.push_back(static_cast<char>(0xc0|(value>>6)));result.push_back(static_cast<char>(0x80|(value&63)));}
    else if(value<0x10000){result.push_back(static_cast<char>(0xe0|(value>>12)));result.push_back(static_cast<char>(0x80|((value>>6)&63)));result.push_back(static_cast<char>(0x80|(value&63)));}
    else {result.push_back(static_cast<char>(0xf0|(value>>18)));result.push_back(static_cast<char>(0x80|((value>>12)&63)));result.push_back(static_cast<char>(0x80|((value>>6)&63)));result.push_back(static_cast<char>(0x80|(value&63)));}
}
template<class C> requires character<C>
std::string utf8(std::basic_string_view<C> source) {
    std::string result;
    if constexpr(std::is_same_v<C,char> || std::is_same_v<C,char8_t>){
        for(auto unit:source)result.push_back(static_cast<char>(unit));
    }else{
        for(std::size_t i=0;i<source.size();++i){
            unsigned value=static_cast<unsigned>(source[i]);
            if constexpr(sizeof(C)==2){
                if(value>=0xd800 && value<=0xdbff){
                    if(++i==source.size())encoding_error();
                    const unsigned low=static_cast<unsigned>(source[i]);
                    if(low<0xdc00 || low>0xdfff)encoding_error();
                    value=0x10000+((value-0xd800)<<10)+(low-0xdc00);
                }
            }
            append_utf8(result,value);
        }
    }
    return result;
}
template<class C> requires character<C>
std::basic_string<C> text(std::string_view source) {
    std::basic_string<C> result;
    if constexpr(std::is_same_v<C,char> || std::is_same_v<C,char8_t>){
        for(char unit:source)result.push_back(static_cast<C>(static_cast<unsigned char>(unit)));
    }else{
        for(std::size_t i=0;i<source.size();){
            unsigned value=0;
            auto decoded=cx_utf8_decode_one(source.data()+i,source.size()-i,&value);
            if(decoded.status!=CX_UTF_OK)encoding_error();
            i+=decoded.consumed;
            if constexpr(sizeof(C)==2){
                if(value>=0x10000){value-=0x10000;result.push_back(static_cast<C>(0xd800+(value>>10)));result.push_back(static_cast<C>(0xdc00+(value&1023)));}
                else result.push_back(static_cast<C>(value));
            }else result.push_back(static_cast<C>(value));
        }
    }
    return result;
}
template<class C> requires character<C>
std::basic_string<cx_fs_char> native(std::basic_string_view<C> source) {
    if constexpr(std::is_same_v<C,cx_fs_char>)return std::basic_string<cx_fs_char>(source);
    else return text<cx_fs_char>(utf8(source));
}
template<std::input_iterator I,std::sentinel_for<I> S>
auto range_text(I first,S last){
    std::basic_string<std::iter_value_t<I>> result;
    for(;first!=last;++first)result.push_back(*first);
    return result;
}
}

namespace std::filesystem {
class path {
public:
    using value_type=cx_fs_char;
    using string_type=basic_string<value_type>;
#if defined(_WIN64)
    static constexpr value_type preferred_separator=L'\\';
#else
    static constexpr value_type preferred_separator='/';
#endif
    enum format {native_format,generic_format,auto_format};
    class iterator;
    using const_iterator=iterator;
private:
    string_type value_;
    friend class iterator;
    static bool separator(value_type c) noexcept {
#if defined(_WIN64)
        return c==L'/' || c==L'\\';
#else
        return c=='/';
#endif
    }
    size_t name_size() const noexcept {
#if defined(_WIN64)
        if(value_.size()>=2 && ((value_[0]>=L'a'&&value_[0]<=L'z') || (value_[0]>=L'A'&&value_[0]<=L'Z')) && value_[1]==L':')return 2;
        if(value_.size()>2 && separator(value_[0]) && separator(value_[1]) && !separator(value_[2])){
            size_t end=2;while(end<value_.size()&&!separator(value_[end]))++end;return end;
        }
#endif
        return 0;
    }
    size_t relative_start() const noexcept {
        auto start=name_size();
        while(start<value_.size()&&separator(value_[start]))++start;
        return start;
    }
    size_t filename_start() const noexcept {
        size_t start=value_.size();
        while(start>name_size()&&!separator(value_[start-1]))--start;
        return start;
    }
    vector<string_type> relative_parts() const {
        vector<string_type> result;
        for(size_t pos=relative_start();pos<value_.size();){
            auto end=pos;while(end<value_.size()&&!separator(value_[end]))++end;
            result.emplace_back(value_.data()+pos,end-pos);
            pos=end;while(pos<value_.size()&&separator(value_[pos]))++pos;
        }
        return result;
    }
    static string_type dot(){return string_type(1,static_cast<value_type>('.'));}
    static string_type dotdot(){return string_type(2,static_cast<value_type>('.'));}
public:
    path() noexcept=default;
    path(const path&)=default;
    path(path&&) noexcept=default;
    path& operator=(const path&)=default;
    path& operator=(path&&) noexcept=default;
    path(string_type&& source,format=auto_format):value_(std::move(source)){}
    template<class C> requires cx::detail::fs::character<C>
    path(const C* source,format=auto_format):path(basic_string_view<C>(source)){}
    template<class C,class Traits> requires cx::detail::fs::character<C>
    path(basic_string_view<C,Traits> source,format=auto_format)
        :value_(cx::detail::fs::native(basic_string_view<C>(source.data(),source.size()))){}
    template<class C,class Traits,class A> requires cx::detail::fs::character<C>
    path(const basic_string<C,Traits,A>& source,format style=auto_format)
        :path(basic_string_view<C>(source.data(),source.size()),style){}
    template<input_iterator I,sentinel_for<I> S> requires cx::detail::fs::character<iter_value_t<I>>
    path(I first,S last,format style=auto_format):path(cx::detail::fs::range_text(first,last),style){}
    template<class Source> requires (!is_same_v<remove_cvref_t<Source>,path> && requires(Source&& x){path(std::forward<Source>(x));})
    path& operator=(Source&& source){path staged(std::forward<Source>(source));swap(staged);return *this;}
    template<class Source> path& assign(Source&& source){return *this=path(std::forward<Source>(source));}
    template<input_iterator I,sentinel_for<I> S> path& assign(I first,S last){return *this=path(first,last);}
    const string_type& native()const noexcept{return value_;}
    const value_type* c_str()const noexcept{return value_.c_str();}
    operator string_type()const{return value_;}
    std::string string()const{return cx::detail::fs::utf8(basic_string_view<value_type>(value_));}
    std::wstring wstring()const{
#if defined(_WIN64)
        return value_;
#else
        return cx::detail::fs::text<wchar_t>(string());
#endif
    }
    std::u8string u8string()const{return cx::detail::fs::text<char8_t>(string());}
    std::u16string u16string()const{return cx::detail::fs::text<char16_t>(string());}
    std::u32string u32string()const{return cx::detail::fs::text<char32_t>(string());}
    std::string generic_string()const{auto result=string();
#if defined(_WIN64)
        for(auto& unit:result)if(unit=='\\')unit='/';
#endif
        return result;
    }
    std::wstring generic_wstring()const{auto result=wstring();
#if defined(_WIN64)
        for(auto& unit:result)if(unit==L'\\')unit=L'/';
#endif
        return result;
    }
    std::u8string generic_u8string()const{return cx::detail::fs::text<char8_t>(generic_string());}
    std::u16string generic_u16string()const{return cx::detail::fs::text<char16_t>(generic_string());}
    std::u32string generic_u32string()const{return cx::detail::fs::text<char32_t>(generic_string());}
    void clear()noexcept{value_.clear();}
    bool empty()const noexcept{return value_.empty();}
    void swap(path& other)noexcept{value_.swap(other.value_);}
    path& make_preferred()noexcept{
#if defined(_WIN64)
        for(auto& unit:value_)if(separator(unit))unit=preferred_separator;
#endif
        return *this;
    }
    path root_name()const{return path(string_type(value_.data(),name_size()));}
    path root_directory()const{return has_root_directory()?path(string_type(1,preferred_separator)):path();}
    path root_path()const{return root_name()/root_directory();}
    path relative_path()const{const auto start=relative_start();return path(string_type(value_.data()+start,value_.size()-start));}
    path parent_path()const{
        if(empty())return {};
        const auto root=relative_start();
        if(root==value_.size())return *this;
        auto end=filename_start();
        while(end>root&&separator(value_[end-1]))--end;
        return path(string_type(value_.data(),end));
    }
    path filename()const{auto start=filename_start();return path(string_type(value_.data()+start,value_.size()-start));}
    path stem()const{
        auto name=filename();auto extension=name.extension();
        return path(string_type(name.value_.data(),name.value_.size()-extension.value_.size()));
    }
    path extension()const{
        auto name=filename();
        if(name.value_==dot()||name.value_==dotdot())return {};
        for(auto pos=name.value_.size();pos>1;--pos)
            if(name.value_[pos-1]==static_cast<value_type>('.'))return path(string_type(name.value_.data()+pos-1,name.value_.size()-pos+1));
        return {};
    }
    bool has_root_name()const noexcept{return name_size()!=0;}
    bool has_root_directory()const noexcept{auto n=name_size();return n<value_.size()&&separator(value_[n]);}
    bool has_root_path()const noexcept{return has_root_name()||has_root_directory();}
    bool has_relative_path()const noexcept{return relative_start()!=value_.size();}
    bool has_parent_path()const{return !parent_path().empty();}
    bool has_filename()const noexcept{return filename_start()<value_.size();}
    bool has_stem()const{return !stem().empty();}
    bool has_extension()const{return !extension().empty();}
    bool is_absolute()const noexcept{
#if defined(_WIN64)
        return has_root_name()&&has_root_directory();
#else
        return has_root_directory();
#endif
    }
    bool is_relative()const noexcept{return !is_absolute();}
    path& operator/=(const path& supplied){
        path other(supplied);
        if(other.is_absolute() || (other.has_root_name() && other.root_name()!=root_name())){*this=std::move(other);return *this;}
        if(other.has_root_directory()){
            auto root=root_name().native();
            value_=root;
            value_.append(other.value_.data()+other.name_size(),other.value_.size()-other.name_size());
            return *this;
        }
        if(has_filename())value_.push_back(preferred_separator);
        value_.append(other.value_.data()+other.name_size(),other.value_.size()-other.name_size());
        return *this;
    }
    template<class Source> path& append(const Source& source){return *this/=path(source);}
    template<input_iterator I,sentinel_for<I> S> path& append(I first,S last){return *this/=path(first,last);}
    path& operator+=(const path& other){value_.append(other.value_);return *this;}
    path& operator+=(value_type unit){value_.push_back(unit);return *this;}
    template<class Source> requires requires(const Source& source){path(source);}
    path& operator+=(const Source& source){return *this+=path(source);}
    template<class Source> path& concat(const Source& source){return *this+=path(source);}
    template<input_iterator I,sentinel_for<I> S> path& concat(I first,S last){return *this+=path(first,last);}
    path& remove_filename(){value_.resize(filename_start());return *this;}
    path& replace_filename(const path& replacement){path staged(replacement);remove_filename();return *this/=staged;}
    path& replace_extension(const path& replacement={}){
        path staged(replacement);
        auto extension_size=extension().native().size();
        value_.resize(value_.size()-extension_size);
        if(!staged.empty()){
            if(staged.native()[0]!=static_cast<value_type>('.'))value_.push_back(static_cast<value_type>('.'));
            value_.append(staged.native());
        }
        return *this;
    }
    int compare(const path& other)const noexcept;
    int compare(const string_type& other)const noexcept{return compare(path(other));}
    int compare(const value_type* other)const noexcept{return compare(path(other));}
    int compare(basic_string_view<value_type> other)const noexcept{return compare(path(other));}
    path lexically_normal()const{
        if(empty())return {};
        const auto dot_value=dot(),parent_value=dotdot();
        auto input=relative_parts();vector<string_type> parts;
        bool trailing=separator(value_.back());
        for(size_t i=0;i<input.size();++i){
            const auto& part=input[i];
            if(part==dot_value){if(i+1==input.size())trailing=true;continue;}
            if(part==parent_value){
                if(!parts.empty()&&parts.back()!=parent_value){parts.pop_back();if(i+1==input.size())trailing=true;}
                else if(!has_root_directory())parts.push_back(part);
            }else parts.push_back(part);
        }
        path result=root_name();if(has_root_directory())result.value_.push_back(preferred_separator);
        for(const auto& part:parts)result/=path(part);
        if(parts.empty()&&!has_root_directory()&&has_relative_path())result.value_.append(dot_value);
        if(trailing&&!parts.empty()&&parts.back()!=parent_value&&!separator(result.value_.back()))result.value_.push_back(preferred_separator);
        return result;
    }
    path lexically_relative(const path& base)const{
        if(root_name()!=base.root_name()||is_absolute()!=base.is_absolute()||(!has_root_directory()&&base.has_root_directory()))return {};
        auto target=relative_parts(),from=base.relative_parts();
        size_t common=0;while(common<target.size()&&common<from.size()&&target[common]==from[common])++common;
        ptrdiff_t parents=0;
        for(size_t i=common;i<from.size();++i){
            if(from[i]==dotdot())--parents;else if(from[i]!=dot()&&!from[i].empty())++parents;
        }
        if(parents<0)return {};
        path result;while(parents--)result/=path(dotdot());
        for(size_t i=common;i<target.size();++i)result/=path(target[i]);
        if(result.empty())return path(dot());
        if(!value_.empty()&&separator(value_.back())&&(!target.empty()&&target.back()!=dotdot()))result/=path();
        return result;
    }
    path lexically_proximate(const path& base)const{auto result=lexically_relative(base);return result.empty()?*this:result;}
    iterator begin()const;
    iterator end()const;
    friend path operator/(path left,const path& right){left/=right;return left;}
    friend bool operator==(const path& a,const path& b)noexcept{return a.compare(b)==0;}
    friend strong_ordering operator<=>(const path& a,const path& b)noexcept{return a.compare(b)<=>0;}
};

class path::iterator {
    const path* owner_=nullptr;
    int stage_=4;
    size_t position_=0,next_=0;
    bool trailing_=false;
    path element_;
    friend class path;
    void relative(size_t position){
        const auto& source=owner_->value_;
        if(position==source.size()){stage_=4;element_.clear();return;}
        position_=position;auto end=position;
        while(end<source.size()&&!path::separator(source[end]))++end;
        element_=path(string_type(source.data()+position,end-position));
        next_=end;while(next_<source.size()&&path::separator(source[next_]))++next_;
        trailing_=end<source.size()&&next_==source.size();stage_=2;
    }
    explicit iterator(const path* owner,bool end):owner_(owner){
        if(end||owner->empty())return;
        if(owner->has_root_name()){stage_=0;element_=owner->root_name();element_.make_preferred();}
        else if(owner->has_root_directory()){stage_=1;element_=owner->root_directory();}
        else relative(0);
    }
public:
    using value_type=path;
    using difference_type=ptrdiff_t;
    using reference=const path&;
    using pointer=const path*;
    using iterator_category=bidirectional_iterator_tag;
    using iterator_concept=bidirectional_iterator_tag;
    iterator()=default;
    reference operator*()const noexcept{return element_;}
    pointer operator->()const noexcept{return &element_;}
    iterator& operator++(){
        if(stage_==0&&owner_->has_root_directory()){stage_=1;element_=owner_->root_directory();}
        else if(stage_==0||stage_==1)relative(owner_->relative_start());
        else if(stage_==2&&trailing_){stage_=3;position_=owner_->value_.size();element_.clear();}
        else if(stage_==2)relative(next_);
        else {stage_=4;element_.clear();}
        return *this;
    }
    iterator operator++(int){auto old=*this;++*this;return old;}
    iterator& operator--(){
        auto current=owner_->begin();
        if(current==*this)terminate();
        for(;;){auto next=current;++next;if(next==*this){*this=std::move(current);return *this;}if(next==owner_->end())terminate();current=std::move(next);}
    }
    iterator operator--(int){auto old=*this;--*this;return old;}
    friend bool operator==(const iterator& a,const iterator& b)noexcept{
        return a.owner_==b.owner_&&a.stage_==b.stage_&&(a.stage_!=2||a.position_==b.position_);
    }
};
inline path::iterator path::begin()const{return iterator(this,false);}
inline path::iterator path::end()const{return iterator(this,true);}
inline int path::compare(const path& other)const noexcept{
    auto a=begin(),b=other.begin();const auto ae=end(),be=other.end();
    while(a!=ae&&b!=be){
        const auto& x=a->native();const auto& y=b->native();
        const auto common=std::min(x.size(),y.size());
        auto order=char_traits<value_type>::compare(x.data(),y.data(),common);
        if(order)return order<0?-1:1;
        if(x.size()!=y.size())return x.size()<y.size()?-1:1;
        ++a;++b;
    }
    return a==ae?(b==be?0:-1):1;
}
inline void swap(path& a,path& b)noexcept{a.swap(b);}
template<class Source> path u8path(const Source& source){return path(source);}
template<input_iterator I,sentinel_for<I> S> path u8path(I first,S last){return path(first,last);}
}
