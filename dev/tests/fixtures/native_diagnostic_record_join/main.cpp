// SPDX-License-Identifier: Apache-2.0
#include "support/driver_fact_records.h"

using cxc::support::DiagnosticSeparatorWork;
using cxc::support::FactRecords;
using cxc::support::join_diagnostic_records;
using cxc::support::replace_diagnostic_separators;
using std::string;

int main(){
    string all;
    all.reserve(256);
    for(unsigned i=0;i<256;++i)all.push_back(static_cast<char>(i));
    const auto* address=all.data();const auto cap=all.capacity();
    DiagnosticSeparatorWork every;
    replace_diagnostic_separators<true>(all,&every);
    if(all.size()!=256||all.data()!=address||all.capacity()!=cap||
       all.c_str()[256]!='\0'||every.examined!=256||every.replaced!=1)return 1;
    for(unsigned i=0;i<256;++i)
        if(static_cast<unsigned char>(all[i])!=(i==10?44:i))return 2;

    const string one("{\"schema\": \"cxc.diagnostic-facts.v1\", \"kind\": \"diagnostic\",\"message\":\"first\\u000a\"}\n");
    const string two("{\"schema\": \"cxc.diagnostic-facts.v1\", \"kind\": \"diagnostic\",\"message\":\"second \xc3\xa9\"}\n");
    string records=one+two;
    if(!FactRecords(records).valid())return 3;
    const auto before=records.size();const auto* stable=records.data();const auto stable_cap=records.capacity();
    DiagnosticSeparatorWork joined;
    if(!join_diagnostic_records<true>(records,&joined)||records.size()!=before-1||
       records.data()!=stable||records.capacity()!=stable_cap||records.c_str()[records.size()]!='\0'||
       joined.examined!=before-1||joined.replaced!=1)return 4;
    const string expected=one.substr(0,one.size()-1)+","+two.substr(0,two.size()-1);
    if(records!=expected)return 5;

    string repeated("\n\n,\n");
    const auto* p=repeated.data();DiagnosticSeparatorWork many;
    replace_diagnostic_separators<true>(repeated,&many);
    if(repeated!=",,,,"||repeated.data()!=p||many.examined!=4||many.replaced!=3)return 6;
    string empty,invalid("no final LF");
    DiagnosticSeparatorWork none;
    if(!join_diagnostic_records<true>(empty,&none)||
       join_diagnostic_records<true>(invalid,&none)||invalid!="no final LF"||
       none.examined!=0||none.replaced!=0)return 7;
    return 42;
}
