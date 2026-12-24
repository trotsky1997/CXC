// SPDX-License-Identifier: Apache-2.0
#include <locale>
#include <optional>
#include "runtime_ieee_test.hpp"
struct marker:std::locale::facet {
    inline static std::locale::id id;
    static inline int alive=0;
    int value;
    explicit marker(int n,std::size_t refs=0):std::locale::facet(refs),value(n){++alive;}
    ~marker()override{--alive;}
};
struct comma:std::numpunct<char> {
    char do_decimal_point()const override{return ',';}
    char do_thousands_sep()const override{return '.';}
    std::string do_grouping()const override{return "\3";}
    std::string do_truename()const override{return "yes";}
    std::string do_falsename()const override{return "no";}
};
static std::ctype<char>* underscores(){
    auto* table=new std::ctype_base::mask[std::ctype<char>::table_size];
    for(std::size_t i=0;i<std::ctype<char>::table_size;++i)table[i]=std::ctype<char>::classic_table()[i];
    table[static_cast<unsigned>('_')]|=std::ctype_base::space;
    return new std::ctype<char>(table,true);
}
int main(){
    const auto base=std::locale::classic();
    runtime_unit::expect(!std::has_facet<marker>(base));
    std::optional<std::locale> saved;
    {
        std::locale first(base,new marker(7));auto copy=first;
        runtime_unit::expect(first.name()=="*"&&std::use_facet<marker>(copy).value==7&&marker::alive==1);
        auto* same=const_cast<marker*>(&std::use_facet<marker>(first));
        std::locale independent(base,same);saved=independent;
        runtime_unit::expect(std::use_facet<marker>(*saved).value==7);
        auto combined=base.combine<marker>(first);runtime_unit::expect(std::use_facet<marker>(combined).value==7);
    }
    runtime_unit::expect(marker::alive==1);saved.reset();runtime_unit::expect(marker::alive==0);
    auto* owned_elsewhere=new marker(9,1);
    {std::locale temporary(base,owned_elsewhere);runtime_unit::expect(std::use_facet<marker>(temporary).value==9);}
    runtime_unit::expect(marker::alive==1);delete owned_elsewhere;runtime_unit::expect(marker::alive==0);
    {
        std::locale spaces(base,underscores());std::locale numbers(base,new comma);
        std::locale combined(spaces,numbers,std::locale::numeric);
        runtime_unit::expect(std::isspace('_',combined)&&!std::isspace('_',base));
        const auto& punctuation=std::use_facet<std::numpunct<char>>(combined);
        runtime_unit::expect(punctuation.decimal_point()==','&&punctuation.grouping()=="\3"&&punctuation.truename()=="yes");
        auto previous=std::locale::global(combined);
        {std::locale current;runtime_unit::expect(std::isspace('_',current)&&current==combined);}
        std::locale::global(previous);
        runtime_unit::expect(std::locale()==previous);
        std::locale unchanged(combined,base,std::locale::none);runtime_unit::expect(unchanged==combined);
    }
#if defined(__cpp_exceptions)
    bool caught=false;try{(void)std::use_facet<marker>(base);}catch(const std::bad_cast&){caught=true;}
    runtime_unit::expect(caught);
#endif
    return runtime_unit::finish();
}
