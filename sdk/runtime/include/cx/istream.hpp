// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_ISTREAM
#include <ostream>
#include <charconv>
#include <cx/float_parse.hpp>
#else
#include "ostream.hpp"
#include "float_parse.hpp"
#endif
#include "stream_value_ops.hpp"
namespace cx::detail::streams {
template<class C> bool space(C c)noexcept{return c==C(' ')||c==C('\t')||c==C('\n')||c==C('\r')||c==C('\f')||c==C('\v');}
}
namespace std {
template<class C,class Traits> class basic_istream : virtual public basic_ios<C,Traits> {
    streamsize count_=0;
    template<class F,class R> R guarded(F&& operation,R fallback){
#if defined(__cpp_exceptions)
        try{return operation();}catch(...){
#ifdef CX_NATIVE_SELECTED_ISTREAM
            if(this->record_exception(ios_base::badbit))throw;
#else
            this->setstate(ios_base::badbit);
#endif
            return fallback;
        }
#else
        (void)fallback;return operation();
#endif
    }
    char ascii(typename Traits::int_type value)const{return Traits::eq_int_type(value,Traits::eof())?'\0':this->narrow(Traits::to_char_type(value),'\0');}
#ifdef CX_NATIVE_SELECTED_ISTREAM
    bool whitespace(C value)const{return cx::detail::streams::space(value);}
#else
    bool whitespace(C value)const{return use_facet<ctype<C>>(this->getloc()).is(ctype_base::space,value);}
#endif
    void ended(ios_base::iostate state){this->setstate(this->rdbuf()&&this->rdbuf()->__io_failed()?ios_base::badbit:state);}
    template<class I> basic_istream& integer(I& output,bool* entered=nullptr){
        sentry gate(*this);if(!gate)return *this;
        if(entered)*entered=true;
        guarded([&]{
            using U=make_unsigned_t<I>;
            auto* buffer=this->rdbuf();auto peek=[&]{return ascii(buffer->sgetc());};
#ifndef CX_NATIVE_SELECTED_ISTREAM
            const auto selected=this->getloc();const auto& punctuation=use_facet<numpunct<C>>(selected);
            const auto grouping=punctuation.grouping();const auto separator=punctuation.thousands_sep();
            const bool grouped=cx::detail::locales::grouping_enabled(grouping);
            vector<size_t> groups;
#endif
            bool negative=false,any=false,overflow=false;
            auto character=peek();if(character=='-'||character=='+'){negative=character=='-';buffer->sbumpc();}
            const auto flags=this->flags()&ios_base::basefield;
            int base=flags==ios_base::hex?16:flags==ios_base::oct?8:flags==0?0:10;
            if((base==0||base==16)&&peek()=='0'){
                buffer->sbumpc();any=true;
                if(peek()=='x'||peek()=='X'){buffer->sbumpc();base=16;any=false;}
                else if(base==0)base=8;
            }
            if(!base)base=10;
            size_t group_size=any?1:0;
            const U limit=is_signed_v<I>?(negative?U(0)-U(numeric_limits<I>::min()):U(numeric_limits<I>::max())):numeric_limits<U>::max();
            U value=0;
            while(true){
#ifndef CX_NATIVE_SELECTED_ISTREAM
                auto next=buffer->sgetc();
                if(grouped&&!Traits::eq_int_type(next,Traits::eof())&&Traits::eq(Traits::to_char_type(next),separator)){
                    groups.push_back(group_size);group_size=0;buffer->sbumpc();continue;
                }
#endif
                const char c=peek();const unsigned digit=c>='0'&&c<='9'?unsigned(c-'0'):c>='a'&&c<='f'?unsigned(c-'a'+10):c>='A'&&c<='F'?unsigned(c-'A'+10):36u;
                if(digit>=unsigned(base))break;
                any=true;++group_size;buffer->sbumpc();
                if(value>limit/U(base)||(value==limit/U(base)&&U(digit)>limit%U(base)))overflow=true;
                if(!overflow)value=U(value*U(base)+U(digit));
            }
            if(Traits::eq_int_type(buffer->sgetc(),Traits::eof()))ended(ios_base::eofbit);
            if(!any){output=0;this->setstate(ios_base::failbit);}
            else if(overflow){output=negative&&is_signed_v<I>?numeric_limits<I>::min():numeric_limits<I>::max();this->setstate(ios_base::failbit);}
            else if constexpr(is_signed_v<I>){output=negative?(value>U(numeric_limits<I>::max())?numeric_limits<I>::min():I(-static_cast<I>(value))):static_cast<I>(value);}
            else output=negative?U(0)-value:value;
#ifndef CX_NATIVE_SELECTED_ISTREAM
            if(!groups.empty()){groups.push_back(group_size);if(!cx::detail::locales::valid_grouping(groups,grouping))this->setstate(ios_base::failbit);}
#endif
            return true;
        },false);return *this;
    }
    template<class F> basic_istream& floating(F& output){
        sentry gate(*this);if(!gate)return *this;
        guarded([&]{
            auto* buffer=this->rdbuf();auto peek=[&]{return ascii(buffer->sgetc());};
#ifndef CX_NATIVE_SELECTED_ISTREAM
            const auto selected=this->getloc();const auto& punctuation=use_facet<numpunct<C>>(selected);
            const auto decimal=punctuation.decimal_point(),separator=punctuation.thousands_sep();
            const auto grouping=punctuation.grouping();const bool grouped=cx::detail::locales::grouping_enabled(grouping);
            vector<size_t> groups;
#else
            const C decimal=C('.');
#endif
            size_t group_size=0;
            string token;auto c=peek();if(c=='-'||c=='+'){buffer->sbumpc();if(c=='-')token.push_back(c);}
            bool any=false,hexadecimal=false;
            if(peek()=='0'){
                token.push_back('0');buffer->sbumpc();any=true;group_size=1;
                if(peek()=='x'||peek()=='X'){
                    hexadecimal=true;buffer->sbumpc();token.pop_back();any=false;group_size=0;
                }
            }
            auto digit=[&](char value){
                return (value>='0'&&value<='9')||(hexadecimal&&((value>='a'&&value<='f')||(value>='A'&&value<='F')));
            };
            auto digits=[&]{while(digit(peek())){any=true;token.push_back(peek());buffer->sbumpc();}};
            while(true){
#ifndef CX_NATIVE_SELECTED_ISTREAM
                auto next=buffer->sgetc();
                if(grouped&&!Traits::eq_int_type(next,Traits::eof())&&Traits::eq(Traits::to_char_type(next),separator)){
                    groups.push_back(group_size);group_size=0;buffer->sbumpc();continue;
                }
#endif
                if(!digit(peek()))break;
                any=true;++group_size;token.push_back(peek());buffer->sbumpc();
            }
            bool grouping_ok=true;
#ifndef CX_NATIVE_SELECTED_ISTREAM
            if(!groups.empty()){groups.push_back(group_size);grouping_ok=cx::detail::locales::valid_grouping(groups,grouping);}
#endif
            auto next=buffer->sgetc();if(!Traits::eq_int_type(next,Traits::eof())&&Traits::eq(Traits::to_char_type(next),decimal)){token.push_back('.');buffer->sbumpc();digits();}
            bool exponent_valid=true;
            if(any&&(hexadecimal?(peek()=='p'||peek()=='P'):(peek()=='e'||peek()=='E'))){
                token.push_back(peek());buffer->sbumpc();
                if(peek()=='+'||peek()=='-'){token.push_back(peek());buffer->sbumpc();}
                exponent_valid=false;
                while(peek()>='0'&&peek()<='9'){exponent_valid=true;token.push_back(peek());buffer->sbumpc();}
            }
            if(Traits::eq_int_type(buffer->sgetc(),Traits::eof()))ended(ios_base::eofbit);
            F parsed=0;
            if(!any||!exponent_valid){output=0;this->setstate(ios_base::failbit);return true;}
            const auto result=std::from_chars(token.data(),token.data()+token.size(),parsed,
                                               hexadecimal?chars_format::hex:chars_format::general);
            if(result.ec==errc::result_out_of_range){
                string fallback;
                if(hexadecimal){
                    const size_t sign=!token.empty()&&token[0]=='-'?1:0;
                    if(sign)fallback.push_back('-');fallback.append("0x");fallback.append(token.data()+sign,token.size()-sign);
                }else fallback=token;
                if constexpr(is_same_v<F,float>)parsed=::strtof(fallback.c_str(),nullptr);else parsed=::strtod(fallback.c_str(),nullptr);
                const auto maximum=numeric_limits<F>::max();
                output=parsed>maximum?maximum:parsed< -maximum?-maximum:parsed;
                this->setstate(ios_base::failbit);
            }else if(result.ec!=errc{}||result.ptr!=token.data()+token.size()){output=0;this->setstate(ios_base::failbit);}
            else output=parsed;
            if(!grouping_ok)this->setstate(ios_base::failbit);
            return true;
        },false);return *this;
    }
    basic_istream& transfer(basic_streambuf<C,Traits>* destination,bool delimited,C delimiter,bool counted){
        if(counted)count_=0;
        sentry gate(*this,true);if(!gate)return *this;
        if(!destination){this->setstate(ios_base::failbit);return *this;}
        streamsize transferred=0;
        guarded([&]{
            while(transferred<numeric_limits<streamsize>::max()){
                const auto next=this->rdbuf()->sgetc();
                if(Traits::eq_int_type(next,Traits::eof())){ended(ios_base::eofbit);break;}
                const auto character=Traits::to_char_type(next);
                if(delimited&&Traits::eq(character,delimiter))break;
                if(Traits::eq_int_type(destination->sputc(character),Traits::eof()))break;
                this->rdbuf()->sbumpc();++transferred;if(counted)count_=transferred;
            }
            return true;
        },false);
        if(!transferred)this->setstate(ios_base::failbit);
        return *this;
    }
    basic_istream& characters(C* destination,streamsize capacity,C delimiter,bool consume_delimiter){
        count_=0;sentry gate(*this,true);
        if(!destination||capacity<=0){this->setstate(ios_base::failbit);return *this;}
        streamsize stored=0;destination[0]=C();
        if(gate)guarded([&]{
            while(true){auto next=this->rdbuf()->sgetc();
                if(Traits::eq_int_type(next,Traits::eof())){ended(ios_base::eofbit);if(!count_)this->setstate(ios_base::failbit);break;}
                if(Traits::eq(Traits::to_char_type(next),delimiter)){
                    if(consume_delimiter){this->rdbuf()->sbumpc();++count_;}else if(!count_)this->setstate(ios_base::failbit);break;
                }
                if(stored==capacity-1){if(consume_delimiter||!count_)this->setstate(ios_base::failbit);break;}
                destination[stored++]=Traits::to_char_type(this->rdbuf()->sbumpc());++count_;
            }return true;
        },false);
        destination[stored]=C();return *this;
    }
protected:
    basic_istream()=default;
    basic_istream(basic_istream&& other):count_(::cx::detail::streams::replace_value(other.count_,0)){this->move(other);}
    void swap(basic_istream& other)noexcept{basic_ios<C,Traits>::swap(other);::cx::detail::streams::swap_value(count_,other.count_);}
    void __take_count(basic_istream& other)noexcept{count_=::cx::detail::streams::replace_value(other.count_,0);}
    void __swap_count(basic_istream& other)noexcept{::cx::detail::streams::swap_value(count_,other.count_);}
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    explicit basic_istream(basic_streambuf<C,Traits>* buffer){this->init(buffer);}
    ~basic_istream()override=default;
    basic_istream(const basic_istream&)=delete;basic_istream& operator=(const basic_istream&)=delete;
    class sentry {
        bool ready_=false;
    public:
        explicit sentry(basic_istream& stream,bool no_skip=false){
            if(!stream.good()){stream.setstate(ios_base::failbit);return;}
            if(stream.tie())stream.tie()->flush();
            if(!no_skip&&(stream.flags()&ios_base::skipws))stream.guarded([&]{
                while(true){auto c=stream.rdbuf()->sgetc();
                    if(Traits::eq_int_type(c,Traits::eof())){stream.ended(ios_base::eofbit|ios_base::failbit);break;}
                    if(!stream.whitespace(Traits::to_char_type(c)))break;
                    stream.rdbuf()->sbumpc();
                }return true;
            },false);
            ready_=stream.good();
        }
        explicit operator bool()const noexcept{return ready_;}
    };
    streamsize gcount()const noexcept{return count_;}
    basic_istream& operator>>(basic_istream&(*manipulator)(basic_istream&)){return manipulator(*this);}
    basic_istream& operator>>(basic_ios<C,Traits>&(*manipulator)(basic_ios<C,Traits>&)){manipulator(*this);return *this;}
    basic_istream& operator>>(ios_base&(*manipulator)(ios_base&)){manipulator(*this);return *this;}
    basic_istream& operator>>(basic_streambuf<C,Traits>* destination){return transfer(destination,false,C(),false);}
    basic_istream& operator>>(short& value){return integer(value);}basic_istream& operator>>(unsigned short& value){return integer(value);}
    basic_istream& operator>>(int& value){return integer(value);}basic_istream& operator>>(unsigned& value){return integer(value);}
    basic_istream& operator>>(long& value){return integer(value);}basic_istream& operator>>(unsigned long& value){return integer(value);}
    basic_istream& operator>>(long long& value){return integer(value);}basic_istream& operator>>(unsigned long long& value){return integer(value);}
    basic_istream& operator>>(float& value){return floating(value);}basic_istream& operator>>(double& value){return floating(value);}
    basic_istream& operator>>(long double&)=delete;
    basic_istream& operator>>(bool& value){
        if(!(this->flags()&ios_base::boolalpha)){long long number=0;bool entered=false;integer(number,&entered);if(entered){value=number!=0;if(number!=0&&number!=1)this->setstate(ios_base::failbit);}return *this;}
        sentry gate(*this);if(!gate)return *this;
        guarded([&]{
            auto* buffer=this->rdbuf();
#ifdef CX_NATIVE_SELECTED_ISTREAM
            const string_view yes="true",no="false";
#else
            const auto selected=this->getloc();const auto& punctuation=use_facet<numpunct<C>>(selected);
            const auto yes=punctuation.truename(),no=punctuation.falsename();
#endif
            bool possible_yes=true,possible_no=true,success=false;size_t position=0;value=false;
            for(;;){
                const bool complete_yes=possible_yes&&position==yes.size(),complete_no=possible_no&&position==no.size();
                if(complete_yes&&!possible_no){value=true;success=true;break;}
                if(complete_no&&!possible_yes){success=true;break;}
                if(complete_yes&&complete_no)break;
                auto c=buffer->sgetc();
                if(Traits::eq_int_type(c,Traits::eof())){
                    ended(ios_base::eofbit);if(complete_yes!=complete_no){value=complete_yes;success=true;}break;
                }
                const auto character=Traits::to_char_type(c);
                const bool next_yes=possible_yes&&position<yes.size()&&Traits::eq(character,yes[position]);
                const bool next_no=possible_no&&position<no.size()&&Traits::eq(character,no[position]);
                if(!next_yes&&!next_no){if(complete_yes!=complete_no){value=complete_yes;success=true;}break;}
                possible_yes=next_yes;possible_no=next_no;++position;buffer->sbumpc();
            }
            if(Traits::eq_int_type(buffer->sgetc(),Traits::eof()))ended(ios_base::eofbit);
            if(!success)this->setstate(ios_base::failbit);return true;
        },false);return *this;
    }
    basic_istream& operator>>(C& character){sentry gate(*this);if(gate)guarded([&]{auto c=this->rdbuf()->sbumpc();if(Traits::eq_int_type(c,Traits::eof()))ended(ios_base::eofbit|ios_base::failbit);else character=Traits::to_char_type(c);return true;},false);return *this;}
    int_type get(){count_=0;sentry gate(*this,true);if(!gate)return Traits::eof();auto c=guarded([&]{return this->rdbuf()->sbumpc();},Traits::eof());
        if(Traits::eq_int_type(c,Traits::eof())){if(!this->bad())ended(ios_base::eofbit|ios_base::failbit);}else count_=1;return c;}
    basic_istream& get(C& character){auto c=get();if(!Traits::eq_int_type(c,Traits::eof()))character=Traits::to_char_type(c);return *this;}
    basic_istream& get(C* destination,streamsize capacity,C delimiter){return characters(destination,capacity,delimiter,false);}
    basic_istream& get(C* destination,streamsize capacity){return get(destination,capacity,this->widen('\n'));}
    basic_istream& get(basic_streambuf<C,Traits>& destination,C delimiter){return transfer(__builtin_addressof(destination),true,delimiter,true);}
    basic_istream& get(basic_streambuf<C,Traits>& destination){return get(destination,this->widen('\n'));}
    basic_istream& getline(C* destination,streamsize capacity,C delimiter){return characters(destination,capacity,delimiter,true);}
    basic_istream& getline(C* destination,streamsize capacity){return getline(destination,capacity,this->widen('\n'));}
    basic_istream& read(C* destination,streamsize count){count_=0;sentry gate(*this,true);if(gate){
        if(count<0||(!destination&&count))this->setstate(ios_base::failbit);
        else {count_=guarded([&]{return this->rdbuf()->sgetn(destination,count);},streamsize(0));if(count_!=count&&!this->bad())ended(ios_base::eofbit|ios_base::failbit);}}
        return *this;
    }
    streamsize readsome(C* destination,streamsize count){count_=0;sentry gate(*this,true);if(!gate)return 0;
        if(count<0||(!destination&&count)){this->setstate(ios_base::failbit);return 0;}
        return guarded([&]{auto available=this->rdbuf()->in_avail();if(available<0)this->setstate(ios_base::eofbit);else if(available>0)count_=this->rdbuf()->sgetn(destination,std::min(count,available));return count_;},streamsize(0));}
    int_type peek(){count_=0;sentry gate(*this,true);if(!gate)return Traits::eof();auto c=guarded([&]{return this->rdbuf()->sgetc();},Traits::eof());if(Traits::eq_int_type(c,Traits::eof())&&!this->bad())ended(ios_base::eofbit);return c;}
    basic_istream& ignore(streamsize limit=1,int_type delimiter=Traits::eof()){
        count_=0;sentry gate(*this,true);if(gate)guarded([&]{while(count_<limit){auto c=this->rdbuf()->sbumpc();if(Traits::eq_int_type(c,Traits::eof())){ended(ios_base::eofbit);break;}++count_;if(Traits::eq_int_type(c,delimiter))break;}return true;},false);return *this;}
    basic_istream& putback(C character){count_=0;this->clear(this->rdstate()&~ios_base::eofbit);sentry gate(*this,true);if(gate)guarded([&]{if(Traits::eq_int_type(this->rdbuf()->sputbackc(character),Traits::eof()))this->setstate(ios_base::badbit);return true;},false);return *this;}
    basic_istream& unget(){count_=0;this->clear(this->rdstate()&~ios_base::eofbit);sentry gate(*this,true);if(gate)guarded([&]{if(Traits::eq_int_type(this->rdbuf()->sungetc(),Traits::eof()))this->setstate(ios_base::badbit);return true;},false);return *this;}
    int sync(){sentry gate(*this,true);if(!gate)return -1;return guarded([&]{auto result=this->rdbuf()->pubsync();if(result==-1)this->setstate(ios_base::badbit);return result;},-1);}
    pos_type tellg(){if(this->fail())return pos_type(off_type(-1));return this->rdbuf()->pubseekoff(0,ios_base::cur,ios_base::in);}
    basic_istream& seekg(pos_type position){this->clear(this->rdstate()&~ios_base::eofbit);if(!this->fail()&&this->rdbuf()->pubseekpos(position,ios_base::in)==pos_type(off_type(-1)))this->setstate(ios_base::failbit);return *this;}
    basic_istream& seekg(off_type offset,ios_base::seekdir direction){this->clear(this->rdstate()&~ios_base::eofbit);if(!this->fail()&&this->rdbuf()->pubseekoff(offset,direction,ios_base::in)==pos_type(off_type(-1)))this->setstate(ios_base::failbit);return *this;}
    basic_istream& __ws(){sentry gate(*this,true);if(gate)guarded([&]{while(true){auto c=this->rdbuf()->sgetc();if(Traits::eq_int_type(c,Traits::eof())){ended(ios_base::eofbit);break;}if(!whitespace(Traits::to_char_type(c)))break;this->rdbuf()->sbumpc();}return true;},false);return *this;}
    template<class Alloc> basic_istream& __string(basic_string<C,Traits,Alloc>& text,bool line,C delimiter){
        auto width=line?streamsize(0):this->width(0);sentry gate(*this,line);if(!gate)return *this;
        guarded([&]{text.clear();bool consumed=false;const auto limit=width>0?static_cast<size_t>(width):text.max_size();
            while(text.size()<limit){auto c=this->rdbuf()->sgetc();if(Traits::eq_int_type(c,Traits::eof())){ended(ios_base::eofbit);break;}auto character=Traits::to_char_type(c);
                if(line?Traits::eq(character,delimiter):whitespace(character)){if(line){this->rdbuf()->sbumpc();consumed=true;}break;}
                this->rdbuf()->sbumpc();text.push_back(character);consumed=true;
            }
            if(!consumed)this->setstate(ios_base::failbit);return true;},false);return *this;
    }
    template<size_t N> basic_istream& operator>>(C(&text)[N]){
        auto width=this->width(0);sentry gate(*this);if(!gate)return *this;
        size_t stored=0;const auto limit=width>0&&static_cast<size_t>(width)<N?static_cast<size_t>(width):N;
        guarded([&]{while(stored+1<limit){auto c=this->rdbuf()->sgetc();if(Traits::eq_int_type(c,Traits::eof())){ended(ios_base::eofbit);break;}if(whitespace(Traits::to_char_type(c)))break;text[stored++]=Traits::to_char_type(this->rdbuf()->sbumpc());}if(!stored)this->setstate(ios_base::failbit);return true;},false);
        text[stored]=C();return *this;
    }
};
template<class C,class Traits> class basic_iostream : public basic_istream<C,Traits>,public basic_ostream<C,Traits>{
public:
    using char_type=C;using traits_type=Traits;using int_type=typename Traits::int_type;
    using pos_type=typename Traits::pos_type;using off_type=typename Traits::off_type;
    explicit basic_iostream(basic_streambuf<C,Traits>* buffer):basic_istream<C,Traits>(buffer),basic_ostream<C,Traits>(buffer){}
    ~basic_iostream()override=default;
    basic_iostream(const basic_iostream&)=delete;basic_iostream& operator=(const basic_iostream&)=delete;
};
template<class C,class Traits> basic_istream<C,Traits>& ws(basic_istream<C,Traits>& stream){return stream.__ws();}
template<class C,class Traits,class Alloc> basic_istream<C,Traits>& operator>>(basic_istream<C,Traits>& stream,basic_string<C,Traits,Alloc>& text){return stream.__string(text,false,C());}
template<class C,class Traits,class Alloc> basic_istream<C,Traits>& getline(basic_istream<C,Traits>& stream,basic_string<C,Traits,Alloc>& text,C delimiter){return stream.__string(text,true,delimiter);}
template<class C,class Traits,class Alloc> basic_istream<C,Traits>& getline(basic_istream<C,Traits>& stream,basic_string<C,Traits,Alloc>& text){return getline(stream,text,stream.widen('\n'));}
}
