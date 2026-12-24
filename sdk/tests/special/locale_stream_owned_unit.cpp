// SPDX-License-Identifier: Apache-2.0
#include <locale>
#include <sstream>
#include <spanstream>
#include <iomanip>
#include "runtime_ieee_test.hpp"
struct comma_punct:std::numpunct<char>{
    char do_decimal_point()const override{return ',';}
    char do_thousands_sep()const override{return '.';}
    std::string do_grouping()const override{return "\3";}
    std::string do_truename()const override{return "yes";}
    std::string do_falsename()const override{return "no";}
};
struct wide_punct:std::numpunct<wchar_t>{
    wchar_t do_decimal_point()const override{return L',';}
    wchar_t do_thousands_sep()const override{return L'\u202f';}
    std::string do_grouping()const override{return "\3";}
};
struct shared_name:std::numpunct<char>{
    std::string do_truename()const override{return "a";}
    std::string do_falsename()const override{return "ab";}
};
struct mapped_digits:std::ctype<char>{
    char do_widen(char c)const override{return c=='1'?'!':c;}
    char do_narrow(char c,char)const override{return c=='!'?'1':c;}
};
struct tracking_buffer:std::stringbuf {
    unsigned called=0;std::locale seen;
    void imbue(const std::locale& value)override{++called;seen=value;}
};
static std::ctype<char>* underscore_space(){
    auto* masks=new std::ctype_base::mask[std::ctype<char>::table_size];
    for(std::size_t i=0;i<std::ctype<char>::table_size;++i)masks[i]=std::ctype<char>::classic_table()[i];
    masks[static_cast<unsigned>('_')]|=std::ctype_base::space;return new std::ctype<char>(masks,true);
}
int main(){
    const auto classic=std::locale::classic();const std::locale numbers(classic,new comma_punct);
    const std::locale selected(numbers,underscore_space());
    {
        tracking_buffer buffer;std::ostream stream(&buffer);auto old=stream.imbue(selected);
        runtime_unit::expect(old==classic&&stream.getloc()==selected&&buffer.getloc()==selected&&buffer.called==1&&buffer.seen==selected);
        buffer.pubimbue(classic);runtime_unit::expect(buffer.getloc()==classic&&stream.getloc()==selected);
    }
    std::ostringstream output;output.imbue(selected);
    output<<std::showpos<<std::internal<<std::setfill('_')<<std::setw(12)<<1234567;
    runtime_unit::expect(output.str()=="+__1.234.567");
    output.str("");output<<std::noshowpos<<std::right<<std::setfill(' ')<<std::fixed<<std::setprecision(2)<<1234.5;
    runtime_unit::expect(output.str()=="1.234,50");
    output.str("");output<<std::boolalpha<<true<<' '<<false;runtime_unit::expect(output.str()=="yes no");
    std::ostringstream moved(std::move(output));
    runtime_unit::expect(moved.getloc()==selected&&moved.rdbuf()->getloc()==selected);
    std::ostringstream other;other.swap(moved);
    runtime_unit::expect(other.getloc()==selected&&other.rdbuf()->getloc()==selected&&moved.getloc()==classic&&moved.rdbuf()->getloc()==classic);
    std::ostringstream copied;copied.copyfmt(other);copied<<1234;
    runtime_unit::expect(copied.getloc()==selected&&copied.rdbuf()->getloc()==classic&&copied.str()=="1.234");
    {
        std::istringstream input("__1.234_2.345,50_yes_no");input.imbue(selected);int integer=0;double real=0;bool yes=false,no=true;
        input>>integer>>real>>std::boolalpha>>yes>>no;
        runtime_unit::expect(!input.fail()&&input.eof()&&integer==1234&&real==2345.5&&yes&&!no);
        std::istringstream words("alpha_beta");words.imbue(selected);std::string first,last;words>>first>>last;
        runtime_unit::expect(first=="alpha"&&last=="beta"&&!words.fail());
        std::istringstream line("__a_b\n");line.imbue(selected);line>>std::ws;std::string text;std::getline(line,text);
        runtime_unit::expect(text=="a_b");
    }
    {
        std::istringstream malformed("12.34 ");malformed.imbue(numbers);int value=0;malformed>>value;
        runtime_unit::expect(malformed.fail()&&value==1234);malformed.clear();runtime_unit::expect(malformed.get()==' ');
        std::istringstream floating("1.23,50 ");floating.imbue(numbers);double real=0;floating>>real;
        runtime_unit::expect(floating.fail()&&real==123.5);
        std::istringstream consecutive("1..234 ");consecutive.imbue(numbers);consecutive>>value;runtime_unit::expect(consecutive.fail()&&value==1234);
    }
    {
        std::locale names(classic,new shared_name);std::istringstream input("a ab");input.imbue(names);bool first=false,second=true;
        input>>std::boolalpha>>first>>second;runtime_unit::expect(first&&!second&&!input.fail());
    }
    {
        std::locale wide_locale(classic,new wide_punct);std::wostringstream wide;wide.imbue(wide_locale);wide<<std::fixed<<std::setprecision(1)<<12345.5;
        runtime_unit::expect(wide.str()==L"12\u202f345,5");
        std::wistringstream input(wide.str());input.imbue(wide_locale);double value=0;input>>value;
        runtime_unit::expect(!input.fail()&&value==12345.5);
    }
    {
        std::locale mapped(classic,new mapped_digits);std::ostringstream output;output.imbue(mapped);output<<12<<' '<<"12";
        runtime_unit::expect(output.str()=="!2 12");std::istringstream input("!2");input.imbue(mapped);int value=0;input>>value;runtime_unit::expect(value==12&&!input.fail());
        char storage[16]{};std::ospanstream bounded{std::span<char>(storage)};bounded.imbue(numbers);bounded<<1234;
        runtime_unit::expect(bounded.getloc()==numbers&&bounded.rdbuf()->getloc()==numbers&&std::string_view(bounded.span().data(),bounded.span().size())=="1.234");
    }
    return runtime_unit::finish();
}
