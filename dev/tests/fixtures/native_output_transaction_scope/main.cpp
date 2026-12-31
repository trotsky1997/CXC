// SPDX-License-Identifier: Apache-2.0
#include "../../../src/driver/native_output_transaction.h"
#include <cstdio>
#include <string>
using driver::NativeOutputTransaction;
static bool matches(const char* path,const char* expected,std::size_t size) {
    FILE* file=std::fopen(path,"rb");if(!file)return false;
    char observed[32];
    const std::size_t n=std::fread(observed,1,sizeof(observed),file);
    const int closed=std::fclose(file);
    if(n!=size||closed!=0)return false;
    for(std::size_t i=0;i<n;++i)if(observed[i]!=expected[i])return false;
    return true;
}
int main() {
    const char final_bytes[4]={'A',0,'B','\n'};
    if(!matches("target.bin","OLD",3))return 1;
    {
        NativeOutputTransaction transaction("target.bin");
        if(!transaction.open()||transaction.open())return 2;
        if(!transaction.output().write(final_bytes,4).good())return 3;
        if(!matches("target.bin","OLD",3))return 4;
        if(!transaction.commit()||transaction.commit())return 5;
    }
    if(!matches("target.bin",final_bytes,4))return 6;
    {
        NativeOutputTransaction transaction("new.bin");
        std::string path;
        if(!transaction.stage_external(path)||transaction.stage_external(path)||path.empty())return 7;
        FILE* file=std::fopen(path.c_str(),"wb");if(!file)return 8;
        const auto n=std::fwrite("EXTERNAL",1,8,file);
        if(std::fclose(file)!=0||n!=8)return 9;
        if(!transaction.commit_external())return 10;
    }
    if(!matches("new.bin","EXTERNAL",8))return 11;
    {
        NativeOutputTransaction transaction("target.bin");
        if(!transaction.open()||!transaction.output().text("aborted").good())return 12;
    }
    if(!matches("target.bin",final_bytes,4))return 13;
    {
        NativeOutputTransaction transaction("target.bin");
        if(!transaction.open())return 14;
        transaction.output().write(nullptr,1);
        if(transaction.commit())return 15;
    }
    if(!matches("target.bin",final_bytes,4))return 16;
    {
        NativeOutputTransaction transaction("target.bin");
        std::string path;
        if(!transaction.stage_external(path)||transaction.commit_external())return 17;
    }
    if(!matches("target.bin",final_bytes,4))return 18;
    const char* invalid[]={"link.bin","directory","pipe","absent/out","directory/"};
    for(unsigned i=0;i<5;++i) {
        NativeOutputTransaction transaction(invalid[i]);
        if(transaction.open())return 19;
    }
    // Real source path of the deliberate foreign symlink leaf; provider
    // must not move it or change either existing target.
    const char bad_stage[]="./.cxc-output-ABC123/payload";
    if(cx::native::publish_staged_output(bad_stage,sizeof(bad_stage),"new.bin",8)>=0)return 20;
    if(cx::native::publish_staged_output("target.bin",11,"new.bin",8)>=0)return 21;
    if(!matches("target.bin",final_bytes,4)||!matches("new.bin","EXTERNAL",8))return 22;
    return 42;
}
