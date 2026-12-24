// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <iomanip>
#include <locale>
#include <limits>
#include <bit>
#include "runtime_ieee_test.hpp"

struct hex_punctuation:std::numpunct<char>{
    char do_decimal_point()const override{return ',';}
    char do_thousands_sep()const override{return '_';}
    std::string do_grouping()const override{return "\2";}
};
struct wide_hex_punctuation:std::numpunct<wchar_t>{
    wchar_t do_decimal_point()const override{return L',';}
};

int main(){
    {
        std::istringstream input("0x1.8p+1 -0XAp-1 0x.8P+2 0x1e2 0x1g 1p2");
        double first=0,second=0,third=0,fourth=0,fifth=0,sixth=0;
        input>>first>>second>>third>>fourth>>fifth;
        runtime_unit::expect(!input.fail()&&first==3&&second==-5&&third==2&&fourth==482&&fifth==1);
        runtime_unit::expect(input.get()=='g');input>>sixth;
        runtime_unit::expect(sixth==1&&input.get()=='p'&&input.get()=='2');
    }
    {
        std::istringstream input("0 0.5 -0.25 0123 0e3");
        double a=1,b=0,c=0,d=0,e=1;input>>a>>b>>c>>d>>e;
        runtime_unit::expect(!input.fail()&&input.eof()&&a==0&&b==0.5&&c==-0.25&&d==123&&e==0);
    }
    {
        std::istringstream input("-0x0p0 0x1p-149 0x1p-1074");float zero=1,small_float=0;double small_double=0;
        input>>zero>>small_float>>small_double;
        runtime_unit::expect(!input.fail()&&input.eof());
        runtime_unit::expect(std::bit_cast<unsigned>(zero)==0x80000000u&&small_float==std::numeric_limits<float>::denorm_min());
        runtime_unit::expect(small_double==std::numeric_limits<double>::denorm_min());
    }
    {
        std::istringstream overflow("0x1p+999999!");double value=0;overflow>>value;
        runtime_unit::expect(overflow.fail()&&value==std::numeric_limits<double>::max());
        overflow.clear();runtime_unit::expect(overflow.get()=='!');
        std::istringstream underflow("-0x1p-999999!");underflow>>value;
        runtime_unit::expect(underflow.fail()&&std::bit_cast<unsigned long long>(value)==0x8000000000000000ULL);
        underflow.clear();runtime_unit::expect(underflow.get()=='!');
    }
    {
        for(const char* text:{"0x!","0x.p2","0x1p!","0x1p+!"}){
            std::istringstream input(text);double value=7;input>>value;
            runtime_unit::expect(input.fail()&&value==0);
            input.clear();runtime_unit::expect(input.peek()!=std::char_traits<char>::eof());
        }
        std::istringstream incomplete("0x1p-");float value=7;incomplete>>value;
        runtime_unit::expect(incomplete.fail()&&incomplete.eof()&&value==0);
    }
    {
        const std::locale selected(std::locale::classic(),new hex_punctuation);
        std::istringstream input("0xAB_CD,8p+1;");input.imbue(selected);double value=0;input>>value;
        runtime_unit::expect(!input.fail()&&value==87963&&input.get()==';');
        std::istringstream malformed("0xA_BCDp0!");malformed.imbue(selected);malformed>>value;
        runtime_unit::expect(malformed.fail()&&value==43981);malformed.clear();runtime_unit::expect(malformed.get()=='!');
        const std::locale wide_selected(std::locale::classic(),new wide_hex_punctuation);
        std::wistringstream wide(L"0X1,8P+2;");wide.imbue(wide_selected);wide>>value;
        runtime_unit::expect(!wide.fail()&&value==6&&wide.get()==L';');
    }
    {
        for(double value:{0.0,-0.0,1.5,-17.25,std::numeric_limits<double>::max(),std::numeric_limits<double>::denorm_min()}){
            std::ostringstream output;output<<std::hexfloat<<value;
            std::istringstream input(output.str());double parsed=1;input>>std::hexfloat>>parsed;
            runtime_unit::expect(!input.fail()&&std::bit_cast<unsigned long long>(parsed)==std::bit_cast<unsigned long long>(value));
        }
    }
    return runtime_unit::finish();
}
