// SPDX-License-Identifier: Apache-2.0
#include "support/driver_fact_records.h"

using cxc::support::FactRecords;
using cxc::support::text_bytes;
using cxc::support::is_simple_json_escape;
using std::string;

const char prefix[]="{\"schema\": \"cxc.diagnostic-facts.v1\", \"kind\": \"diagnostic\",";
bool valid(const string& tail){
    const string record=string(prefix)+tail;
    return FactRecords(record).valid();
}
bool expected_hex(unsigned v){
    return (v>=48&&v<=57)||(v>=65&&v<=70)||(v>=97&&v<=102);
}
bool expected_simple(unsigned v){
    return v==34||v==92||v==47||v==98||v==102||v==110||v==114||v==116;
}
int main(){
    for(unsigned v=0;v<256;++v){
        if(IsHexDigit(static_cast<int32_t>(v))!=expected_hex(v)||
           is_simple_json_escape(static_cast<unsigned char>(v))!=expected_simple(v))return 1;
    }
    const string base=string(prefix)+"\"message\":\"\\u";
    string hex=base+"0000\"}\n";
    const auto* stable=hex.data();const auto cap=hex.capacity();
    unsigned hex_accept=0;
    for(unsigned pos=0;pos<4;++pos){
        for(unsigned v=0;v<256;++v){
            hex[base.size()+pos]=static_cast<char>(v);
            const bool accepted=FactRecords(hex).valid();
            if(accepted!=expected_hex(v))return 2;
            if(accepted)++hex_accept;
        }
        hex[base.size()+pos]='0';
    }
    if(hex_accept!=88||hex.data()!=stable||hex.capacity()!=cap)return 3;
    const string simple_base=string(prefix)+"\"message\":\"\\";
    string simple=simple_base+"n\"}\n";
    unsigned simple_accept=0;
    for(unsigned v=0;v<256;++v){
        simple[simple_base.size()]=static_cast<char>(v);
        const bool accepted=FactRecords(simple).valid();
        if(accepted!=expected_simple(v))return 4;
        if(accepted)++simple_accept;
    }
    if(simple_accept!=8)return 5;
    if(!valid("\"message\":\"\\u00aF\\u0000\",\"num\":-17,\"array\":[true,false,null]}\n")||
       !valid("\"message\":\"\xc3\xa9\"}\n"))return 6;
    if(valid("\"message\":\"\\u123\"}\n")||valid("\"message\":\"\\u123g\"}\n")||
       valid("\"message\":\"\\q\"}\n")||valid("\"message\":\"\\u0000\"}")||
       valid("\"num\":01}\n")||valid("\"num\":1.5}\n"))return 7;
    const char nul[]={'a','\0','b'};
    const char invalid[]={static_cast<char>(0xff)};
    if(text_bytes(string(nul,3))||text_bytes(string(invalid,1))||
       FactRecords(string("bad")).valid())return 8;
    string nested="\"value\":";
    for(unsigned i=0;i<31;++i)nested.push_back('[');
    nested+="0";
    for(unsigned i=0;i<31;++i)nested.push_back(']');
    nested+="}\n";
    if(!valid(nested))return 9;
    nested="\"value\":";
    for(unsigned i=0;i<32;++i)nested.push_back('[');
    nested+="0";
    for(unsigned i=0;i<32;++i)nested.push_back(']');
    nested+="}\n";
    if(valid(nested))return 10;
    const string record=base+"0000\"}\n";
    if(!FactRecords(record+record).valid()||!FactRecords(string()).valid())return 11;
    return 42;
}
