// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/locale.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_LOCALE
#define _GLIBCXX_LOCALE 1
#endif
#ifndef _LOCALE_CLASSES_H
#define _LOCALE_CLASSES_H 1
#endif
#ifndef _LOCALE_FACETS_H
#define _LOCALE_FACETS_H 1
#endif
#ifndef _LOCALE_FWD_H
#define _LOCALE_FWD_H 1
#endif
#include "stdexcept.hpp"
#include <array>
#include <typeinfo>
extern "C" void cxcrt_wait32(const unsigned*,unsigned)noexcept;
extern "C" void cxcrt_wake32(const unsigned*,bool)noexcept;

namespace cx::detail::locales {
[[noreturn]]inline void unsupported(){
#if defined(__cpp_exceptions)
    throw std::runtime_error("native locale supports C and POSIX names");
#else
    std::terminate();
#endif
}
[[noreturn]]inline void missing(){
#if defined(__cpp_exceptions)
    throw std::bad_cast();
#else
    std::terminate();
#endif
}
class lock {
    unsigned* word_;
public:
    explicit lock(unsigned& word)noexcept:word_(&word){while(__atomic_exchange_n(word_,1u,__ATOMIC_ACQUIRE))cxcrt_wait32(word_,1);}
    ~lock(){__atomic_store_n(word_,0u,__ATOMIC_RELEASE);cxcrt_wake32(word_,true);}
};
}
namespace std {
class locale;
template<class Facet>const Facet& use_facet(const locale&);
template<class Facet>bool has_facet(const locale&)noexcept;
template<class C>class ctype;
template<class C>class numpunct;
template<class C>class collate;

class locale {
public:
    using category=int;
    static constexpr category none=0,collate=1,ctype=2,monetary=4,numeric=8,time=16,messages=32,all=63;
    class id {
    public:
        constexpr id()noexcept=default;
        id(const id&)=delete;id& operator=(const id&)=delete;
    };
    class facet {
        mutable unsigned long long references_=0;
        bool immortal_;
        friend class locale;
        void retain()const noexcept{__atomic_add_fetch(&references_,1ULL,__ATOMIC_RELAXED);}
        void release()const noexcept{if(__atomic_sub_fetch(&references_,1ULL,__ATOMIC_ACQ_REL)==0&&!immortal_)delete this;}
    protected:
        explicit facet(size_t refs=0)noexcept:immortal_(refs!=0){}
        virtual ~facet()=default;
        facet(const facet&)=delete;facet& operator=(const facet&)=delete;
    };
private:
    struct entry {const id* key;facet* value;category group;};
    struct state {
        vector<entry> entries;
        string name;
        explicit state(string value):name(std::move(value)){}
        state(const state& other):entries(other.entries),name(other.name){for(auto item:entries)item.value->retain();}
        ~state(){for(auto item:entries)item.value->release();}
    };
    struct facet_guard {
        facet* value;
        explicit facet_guard(facet* p)noexcept:value(p){value->retain();}
        ~facet_guard(){if(value)value->release();}
        void dismiss()noexcept{value=nullptr;}
    };
    shared_ptr<state> state_;
    struct direct {};
    explicit locale(direct,shared_ptr<state> state)noexcept:state_(std::move(state)){}
    static shared_ptr<state> classic_state();
    static shared_ptr<state>& global_state(){static shared_ptr<state> current=classic_state();return current;}
    static unsigned& global_lock()noexcept{static unsigned word=0;return word;}
    static bool classic_name(const char* name)noexcept{
        if(!name)return false;
        return (name[0]=='C'&&name[1]==0)||(name[0]=='P'&&name[1]=='O'&&name[2]=='S'&&name[3]=='I'&&name[4]=='X'&&name[5]==0);
    }
    static void replace(state& target,const id& key,facet* value,category group){
        facet_guard held(value);
        for(auto& item:target.entries)if(item.key==&key){auto* previous=item.value;item.value=value;item.group=group;held.dismiss();previous->release();return;}
        target.entries.push_back({&key,value,group});held.dismiss();
    }
    const facet* find(const id& key)const noexcept{for(auto item:state_->entries)if(item.key==&key)return item.value;return nullptr;}
    template<class F>static constexpr category group(){if constexpr(requires{F::__category;})return F::__category;else return none;}
    template<class F>friend const F& use_facet(const locale&);
    template<class F>friend bool has_facet(const locale&)noexcept;
public:
    locale()noexcept{cx::detail::locales::lock held(global_lock());state_=global_state();}
    locale(const locale&)noexcept=default;
    locale& operator=(const locale&)noexcept=default;
    explicit locale(const char* name){if(!classic_name(name))cx::detail::locales::unsupported();state_=classic_state();}
    explicit locale(const string& name):locale(name.c_str()){}
    template<class Facet>locale(const locale& base,Facet* value):state_(base.state_){
        static_assert(is_base_of_v<facet,Facet>,"locale stores facet-derived objects");
        if(!value)return;
        facet_guard held(value);auto staged=make_shared<state>(*base.state_);replace(*staged,Facet::id,value,group<Facet>());staged->name="*";state_=std::move(staged);
    }
    locale(const locale& base,const locale& other,category categories):state_(base.state_){
        if(categories&~all)cx::detail::locales::unsupported();if(categories==none)return;
        auto staged=make_shared<state>(*base.state_);
        for(auto item:other.state_->entries)if(item.group&categories)replace(*staged,*item.key,item.value,item.group);
        if(base.state_->name!=other.state_->name||base.state_->name=="*")staged->name="*";
        state_=std::move(staged);
    }
    locale(const locale& base,const char* name,category categories):locale(base,locale(name),categories){}
    locale(const locale& base,const string& name,category categories):locale(base,name.c_str(),categories){}
    template<class Facet>locale combine(const locale& other)const{
        const auto* value=other.find(Facet::id);if(!value)cx::detail::locales::missing();
        auto staged=make_shared<state>(*state_);replace(*staged,Facet::id,const_cast<facet*>(value),group<Facet>());staged->name="*";
        return locale(direct{},std::move(staged));
    }
    string name()const{return state_->name;}
    bool operator==(const locale& other)const noexcept{return state_==other.state_||(state_->name!="*"&&state_->name==other.state_->name);}
    template<class C,class T,class A>bool operator()(const basic_string<C,T,A>& a,const basic_string<C,T,A>& b)const;
    static const locale& classic(){static const locale value(direct{},classic_state());return value;}
    static locale global(const locale& value){cx::detail::locales::lock held(global_lock());auto previous=global_state();global_state()=value.state_;return locale(direct{},std::move(previous));}
};
template<class Facet>const Facet& use_facet(const locale& selected){
    static_assert(is_base_of_v<locale::facet,Facet>,"use_facet requires a locale facet");
    auto* value=selected.find(Facet::id);if(!value)cx::detail::locales::missing();return *static_cast<const Facet*>(value);
}
template<class Facet>bool has_facet(const locale& selected)noexcept{
    static_assert(is_base_of_v<locale::facet,Facet>,"has_facet requires a locale facet");return selected.find(Facet::id)!=nullptr;
}

struct ctype_base {
    using mask=unsigned short;
    static constexpr mask space=1,print=2,cntrl=4,upper=8,lower=16,alpha=32,digit=64,punct=128,xdigit=256,blank=512;
    static constexpr mask alnum=alpha|digit,graph=alnum|punct;
};
}
namespace cx::detail::locales {
constexpr std::ctype_base::mask classify(unsigned value)noexcept{
    using B=std::ctype_base;unsigned mask=0;
    if(value>127)return 0;
    if(value==' '||(value>=9&&value<=13))mask|=B::space;
    if(value==' '||value==9)mask|=B::blank;
    if(value<32||value==127)mask|=B::cntrl;
    if(value>=32&&value<=126)mask|=B::print;
    if(value>='A'&&value<='Z')mask|=B::upper|B::alpha;
    if(value>='a'&&value<='z')mask|=B::lower|B::alpha;
    if(value>='0'&&value<='9')mask|=B::digit|B::xdigit;
    if((value>='a'&&value<='f')||(value>='A'&&value<='F'))mask|=B::xdigit;
    if(value>=33&&value<=126&&!(mask&(B::alpha|B::digit)))mask|=B::punct;
    return static_cast<B::mask>(mask);
}
template<class C>constexpr unsigned point(C value)noexcept{return static_cast<unsigned>(static_cast<std::make_unsigned_t<C>>(value));}
template<class C>constexpr C lower(C value)noexcept{return value>=C('A')&&value<=C('Z')?C(value+C('a'-'A')):value;}
template<class C>constexpr C upper(C value)noexcept{return value>=C('a')&&value<=C('z')?C(value-C('a'-'A')):value;}
template<class C>std::basic_string<C> word(const char* text){std::basic_string<C> result;while(*text)result.push_back(C(*text++));return result;}
}
namespace std {
template<class C>class ctype:public locale::facet,public ctype_base {
public:
    using char_type=C;
    inline static locale::id id;
    static constexpr locale::category __category=locale::ctype;
    explicit ctype(size_t refs=0):locale::facet(refs){}
    bool is(mask selected,C value)const{return do_is(selected,value);}
    const C* is(const C* first,const C* last,mask* destination)const{return do_is(first,last,destination);}
    const C* scan_is(mask selected,const C* first,const C* last)const{return do_scan_is(selected,first,last);}
    const C* scan_not(mask selected,const C* first,const C* last)const{return do_scan_not(selected,first,last);}
    C toupper(C value)const{return do_toupper(value);}
    const C* toupper(C* first,const C* last)const{return do_toupper(first,last);}
    C tolower(C value)const{return do_tolower(value);}
    const C* tolower(C* first,const C* last)const{return do_tolower(first,last);}
    C widen(char value)const{return do_widen(value);}
    const char* widen(const char* first,const char* last,C* destination)const{return do_widen(first,last,destination);}
    char narrow(C value,char fallback)const{return do_narrow(value,fallback);}
    const C* narrow(const C* first,const C* last,char fallback,char* destination)const{return do_narrow(first,last,fallback,destination);}
protected:
    ~ctype()override=default;
    virtual bool do_is(mask selected,C value)const{return (cx::detail::locales::classify(cx::detail::locales::point(value))&selected)!=0;}
    virtual const C* do_is(const C* first,const C* last,mask* destination)const{for(auto p=first;p!=last;++p)*destination++=cx::detail::locales::classify(cx::detail::locales::point(*p));return last;}
    virtual const C* do_scan_is(mask selected,const C* first,const C* last)const{while(first!=last&&!do_is(selected,*first))++first;return first;}
    virtual const C* do_scan_not(mask selected,const C* first,const C* last)const{while(first!=last&&do_is(selected,*first))++first;return first;}
    virtual C do_toupper(C value)const{return cx::detail::locales::upper(value);}
    virtual const C* do_toupper(C* first,const C* last)const{for(auto p=first;p!=last;++p)*p=do_toupper(*p);return last;}
    virtual C do_tolower(C value)const{return cx::detail::locales::lower(value);}
    virtual const C* do_tolower(C* first,const C* last)const{for(auto p=first;p!=last;++p)*p=do_tolower(*p);return last;}
    virtual C do_widen(char value)const{return C(static_cast<unsigned char>(value));}
    virtual const char* do_widen(const char* first,const char* last,C* destination)const{for(auto p=first;p!=last;++p)*destination++=do_widen(*p);return last;}
    virtual char do_narrow(C value,char fallback)const{return cx::detail::locales::point(value)<=255?static_cast<char>(value):fallback;}
    virtual const C* do_narrow(const C* first,const C* last,char fallback,char* destination)const{for(auto p=first;p!=last;++p)*destination++=do_narrow(*p,fallback);return last;}
};

template<>class ctype<char>:public locale::facet,public ctype_base {
    const mask* table_;
    bool delete_;
public:
    using char_type=char;
    inline static locale::id id;
    static constexpr locale::category __category=locale::ctype;
    static constexpr size_t table_size=256;
    static const mask* classic_table()noexcept{
        static constexpr auto masks=[] {array<mask,table_size> result{};for(size_t i=0;i<table_size;++i)result[i]=cx::detail::locales::classify(static_cast<unsigned>(i));return result;}();
        return masks.data();
    }
    explicit ctype(const mask* table=nullptr,bool del=false,size_t refs=0):locale::facet(refs),table_(table?table:classic_table()),delete_(table&&del){}
    const mask* table()const noexcept{return table_;}
    bool is(mask selected,char value)const{return (table_[static_cast<unsigned char>(value)]&selected)!=0;}
    const char* is(const char* first,const char* last,mask* destination)const{for(auto p=first;p!=last;++p)*destination++=table_[static_cast<unsigned char>(*p)];return last;}
    const char* scan_is(mask selected,const char* first,const char* last)const{while(first!=last&&!is(selected,*first))++first;return first;}
    const char* scan_not(mask selected,const char* first,const char* last)const{while(first!=last&&is(selected,*first))++first;return first;}
    char toupper(char value)const{return do_toupper(value);}
    const char* toupper(char* first,const char* last)const{return do_toupper(first,last);}
    char tolower(char value)const{return do_tolower(value);}
    const char* tolower(char* first,const char* last)const{return do_tolower(first,last);}
    char widen(char value)const{return do_widen(value);}
    const char* widen(const char* first,const char* last,char* destination)const{return do_widen(first,last,destination);}
    char narrow(char value,char fallback)const{return do_narrow(value,fallback);}
    const char* narrow(const char* first,const char* last,char fallback,char* destination)const{return do_narrow(first,last,fallback,destination);}
protected:
    ~ctype()override{if(delete_)delete[] table_;}
    virtual char do_toupper(char value)const{return cx::detail::locales::upper(value);}
    virtual const char* do_toupper(char* first,const char* last)const{for(auto p=first;p!=last;++p)*p=do_toupper(*p);return last;}
    virtual char do_tolower(char value)const{return cx::detail::locales::lower(value);}
    virtual const char* do_tolower(char* first,const char* last)const{for(auto p=first;p!=last;++p)*p=do_tolower(*p);return last;}
    virtual char do_widen(char value)const{return value;}
    virtual const char* do_widen(const char* first,const char* last,char* destination)const{for(auto p=first;p!=last;++p)*destination++=do_widen(*p);return last;}
    virtual char do_narrow(char value,char)const{return value;}
    virtual const char* do_narrow(const char* first,const char* last,char fallback,char* destination)const{for(auto p=first;p!=last;++p)*destination++=do_narrow(*p,fallback);return last;}
};

template<class C>class numpunct:public locale::facet {
public:
    using char_type=C;using string_type=basic_string<C>;
    inline static locale::id id;
    static constexpr locale::category __category=locale::numeric;
    explicit numpunct(size_t refs=0):locale::facet(refs){}
    C decimal_point()const{return do_decimal_point();}C thousands_sep()const{return do_thousands_sep();}
    string grouping()const{return do_grouping();}string_type truename()const{return do_truename();}string_type falsename()const{return do_falsename();}
protected:
    ~numpunct()override=default;
    virtual C do_decimal_point()const{return C('.');}virtual C do_thousands_sep()const{return C(',');}
    virtual string do_grouping()const{return {};}
    virtual string_type do_truename()const{return cx::detail::locales::word<C>("true");}
    virtual string_type do_falsename()const{return cx::detail::locales::word<C>("false");}
};
template<class C>class collate:public locale::facet {
public:
    using char_type=C;using string_type=basic_string<C>;
    inline static locale::id id;
    static constexpr locale::category __category=locale::collate;
    explicit collate(size_t refs=0):locale::facet(refs){}
    int compare(const C* first,const C* last,const C* other,const C* other_last)const{return do_compare(first,last,other,other_last);}
    string_type transform(const C* first,const C* last)const{return do_transform(first,last);}
    long hash(const C* first,const C* last)const{return do_hash(first,last);}
protected:
    ~collate()override=default;
    virtual int do_compare(const C* first,const C* last,const C* other,const C* other_last)const{
        const auto size=static_cast<size_t>(last-first),other_size=static_cast<size_t>(other_last-other);
        auto order=char_traits<C>::compare(first,other,std::min(size,other_size));return order?order:size<other_size?-1:size>other_size?1:0;
    }
    virtual string_type do_transform(const C* first,const C* last)const{return string_type(first,last);}
    virtual long do_hash(const C* first,const C* last)const{unsigned long result=0;for(;first!=last;++first)result=result*131+cx::detail::locales::point(*first);return static_cast<long>(result);}
};

inline shared_ptr<locale::state> locale::classic_state(){
    struct narrow_ctype final:std::ctype<char>{narrow_ctype():std::ctype<char>(nullptr,false,1){}~narrow_ctype()override=default;};
    struct wide_ctype final:std::ctype<wchar_t>{wide_ctype():std::ctype<wchar_t>(1){}~wide_ctype()override=default;};
    struct narrow_punct final:numpunct<char>{narrow_punct():numpunct<char>(1){}~narrow_punct()override=default;};
    struct wide_punct final:numpunct<wchar_t>{wide_punct():numpunct<wchar_t>(1){}~wide_punct()override=default;};
    struct narrow_collate final:std::collate<char>{narrow_collate():std::collate<char>(1){}~narrow_collate()override=default;};
    struct wide_collate final:std::collate<wchar_t>{wide_collate():std::collate<wchar_t>(1){}~wide_collate()override=default;};
    static narrow_ctype chars;static wide_ctype wide;static narrow_punct punctuation;static wide_punct wide_punctuation;static narrow_collate order;static wide_collate wide_order;
    static auto selected=[] {
        auto result=make_shared<state>(string("C"));
        replace(*result,std::ctype<char>::id,&chars,ctype);replace(*result,std::ctype<wchar_t>::id,&wide,ctype);
        replace(*result,numpunct<char>::id,&punctuation,numeric);replace(*result,numpunct<wchar_t>::id,&wide_punctuation,numeric);
        replace(*result,std::collate<char>::id,&order,collate);replace(*result,std::collate<wchar_t>::id,&wide_order,collate);
        return result;
    }();
    return selected;
}
template<class C,class T,class A>bool locale::operator()(const basic_string<C,T,A>& a,const basic_string<C,T,A>& b)const{return use_facet<std::collate<C>>(*this).compare(a.data(),a.data()+a.size(),b.data(),b.data()+b.size())<0;}

template<class C>bool isspace(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::space,value);}
template<class C>bool isprint(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::print,value);}
template<class C>bool iscntrl(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::cntrl,value);}
template<class C>bool isupper(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::upper,value);}
template<class C>bool islower(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::lower,value);}
template<class C>bool isalpha(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::alpha,value);}
template<class C>bool isdigit(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::digit,value);}
template<class C>bool ispunct(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::punct,value);}
template<class C>bool isxdigit(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::xdigit,value);}
template<class C>bool isalnum(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::alnum,value);}
template<class C>bool isgraph(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::graph,value);}
template<class C>bool isblank(C value,const locale& selected){return use_facet<ctype<C>>(selected).is(ctype_base::blank,value);}
template<class C>C toupper(C value,const locale& selected){return use_facet<ctype<C>>(selected).toupper(value);}
template<class C>C tolower(C value,const locale& selected){return use_facet<ctype<C>>(selected).tolower(value);}
}
