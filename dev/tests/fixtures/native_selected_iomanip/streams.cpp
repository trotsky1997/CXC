// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <iomanip>
#include <string>
#include <limits>
#include <locale>
#include <system_error>
int main(){
    std::ostringstream out;
    if(out.imbue(std::locale::classic()).name()!="C")return 1;
    out<<"shard-"<<std::setw(6)<<std::setfill('0')<<42<<".jsonl";
    if(out.str()!="shard-000042.jsonl")return 2;
    std::istringstream input("22.42 0x2a 010 false true -12 +5 8.5e-1");
    int x=0,y=0,z=0,w=0,a=0,b=0;
    char dot=0;bool yes=false,no=true;double time=0;
    if(!(input>>x>>dot>>y)||x!=22||dot!='.'||y!=42)return 3;
    if(!(input>>std::setbase(0)>>z>>w)||z!=42||w!=8)return 4;
    if(!(input>>std::boolalpha>>no>>yes)||!yes||no)return 5;
    if(!(input>>std::dec>>a>>b>>time)||a!=-12||b!=5||time!=0.85)return 6;
    if(!input.eof()||input.fail())return 7;
    std::istringstream overflow("2147483648");
    if(overflow>>x||x!=std::numeric_limits<int>::max()||!overflow.eof())return 8;
    std::string word="a b\"c\\";
    std::stringstream text;
    text<<std::quoted(word);
    std::string decoded;
    if(!(text>>std::quoted(decoded))||decoded!=word)return 9;
    try{throw std::ios_base::failure("read");}
    catch(const std::system_error& e){if(e.code()!=std::make_error_code(std::io_errc::stream))return 10;}
    return 42;
}
