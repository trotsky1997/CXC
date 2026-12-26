// SPDX-License-Identifier: Apache-2.0
#include <string>
#include "../../../cxc_interpret_input_path.h"

using std::string;
using std::to_string;
using cxc::interpretation::input_plan_lowir_path;

bool exact(const string& value,const char* expected) {
    return value==expected && value.data()[value.size()]=='\0';
}

int main(){
    // All six real overloads, exact Linux x64 extrema and zero.
    if(!exact(to_string(-2147483647-1),"-2147483648")||
       !exact(to_string(2147483647),"2147483647")||
       !exact(to_string(4294967295U),"4294967295")||
       !exact(to_string(0U),"0")||!exact(to_string(0),"0"))return 1;
    if(!exact(to_string(-9223372036854775807L-1L),"-9223372036854775808")||
       !exact(to_string(9223372036854775807L),"9223372036854775807")||
       !exact(to_string(18446744073709551615UL),"18446744073709551615")||
       !exact(to_string(0L),"0")||!exact(to_string(0UL),"0"))return 2;
    if(!exact(to_string(-9223372036854775807LL-1LL),"-9223372036854775808")||
       !exact(to_string(9223372036854775807LL),"9223372036854775807")||
       !exact(to_string(18446744073709551615ULL),"18446744073709551615")||
       !exact(to_string(0LL),"0")||!exact(to_string(0ULL),"0"))return 3;
    // Independent expected digit patterns, no formatter or parsing round trip.
    unsigned long long power=1;
    char zeros[21]={};
    zeros[0]='1';
    char nines[21]={};
    for(unsigned width=1;width<=19;++width){
        zeros[width]='0';zeros[width+1]='\0';
        nines[width-1]='9';nines[width]='\0';
        power*=10ULL;
        if(!exact(to_string(power),zeros)||!exact(to_string(power-1),nines))return 4;
        zeros[width]='1';
        if(!exact(to_string(power+1),zeros))return 5;
        zeros[width]='0';
        if(width<=18){
            char negative[22]={};
            negative[0]='-';
            for(unsigned i=0;i<=width;++i)negative[i+1]=zeros[i];
            if(!exact(to_string(-static_cast<long long>(power)),negative))return 6;
        }
    }
    if(!exact(to_string(-1),"-1")||!exact(to_string(-9),"-9")||
       !exact(to_string(-10),"-10")||!exact(to_string(-11),"-11"))return 7;
    if(!exact(to_string(static_cast<unsigned char>(255)),"255")||
       !exact(to_string(static_cast<short>(-32768)),"-32768"))return 8;
    // Exact production path helper, not a reimplemented path expression.
    if(!exact(input_plan_lowir_path("tmp",0),"tmp/program-0.lowir")||
       !exact(input_plan_lowir_path("tmp/",9),"tmp/program-9.lowir")||
       !exact(input_plan_lowir_path("C:\\tmp\\",10),"C:\\tmp\\program-10.lowir")||
       !exact(input_plan_lowir_path("tmp",99),"tmp/program-99.lowir")||
       !exact(input_plan_lowir_path("tmp",100),"tmp/program-100.lowir")||
       !exact(input_plan_lowir_path("tmp",255),"tmp/program-255.lowir"))return 9;
    return 42;
}
