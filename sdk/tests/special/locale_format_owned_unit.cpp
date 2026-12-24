// SPDX-License-Identifier: Apache-2.0
#include <locale>
#include <format>
#include "runtime_ieee_test.hpp"
struct punctuation:std::numpunct<char>{
    char do_decimal_point()const override{return ',';}
    char do_thousands_sep()const override{return '.';}
    std::string do_grouping()const override{return "\3";}
    std::string do_truename()const override{return "yes";}
    std::string do_falsename()const override{return "no";}
};
int main(){
    std::locale selected(std::locale::classic(),new punctuation);
    runtime_unit::expect(std::format(selected,"{:L}",1234567)=="1.234.567");
    runtime_unit::expect(std::format(selected,"{:.2Lf}",1234.5)=="1.234,50");
    runtime_unit::expect(std::format(selected,"{:L} {:L}",true,false)=="yes no");
    runtime_unit::expect(std::format(selected,"{} {}",1234567,true)=="1234567 true");
    runtime_unit::expect(std::format(selected,"{:>12L}",1234567)=="   1.234.567");
    runtime_unit::expect(std::format(selected,"{:+012L}",1234567)=="+001.234.567");
    runtime_unit::expect(std::formatted_size(selected,"{:.2Lf}",1234.5)==8);
    char out[5]{'?','?','?','?','!'};auto cut=std::format_to_n(out,4,selected,"{:L}",1234567);
    runtime_unit::expect(cut.out==out+4&&cut.size==9&&std::string_view(out,4)=="1.23"&&out[4]=='!');
    std::string_view dynamic="{:L}";runtime_unit::expect(std::format(selected,std::runtime_format(dynamic),1234)=="1.234");
    auto previous=std::locale::global(selected);runtime_unit::expect(std::format("{:L}",1234)=="1.234");std::locale::global(previous);
    runtime_unit::expect(std::format("{:L}",1234)=="1234");
    return runtime_unit::finish();
}
