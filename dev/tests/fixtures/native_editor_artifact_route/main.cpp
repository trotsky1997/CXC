// SPDX-License-Identifier: Apache-2.0
#include "driver/editor_facts_output.h"
#include <cstdio>
using driver::SemanticArtifactOutput;
namespace bytes=cxc::support::byte_output;
static bool old_bytes() {
    FILE* f=std::fopen("facts.bin","rb");
    if(!f)return false;
    char observed[4];const auto n=std::fread(observed,1,sizeof(observed),f);
    const int closed=std::fclose(f);
    return n==3&&closed==0&&observed[0]=='O'&&observed[1]=='L'&&observed[2]=='D';
}
int main() {
    const char payload[5]={'A',0,static_cast<char>(0xff),'\n','B'};
    {
        SemanticArtifactOutput route("facts.bin",true);
        if(!route.file_destination()||!route.open()||route.open()||!bytes::write_data(route.output(),"abandon",7)||!old_bytes())return 1;
        // Caller analysis/alias refusal: no finish, no publication.
    }
    if(!old_bytes())return 2;
    {
        SemanticArtifactOutput route("facts.bin",true);
        if(!route.open()||!bytes::write_data(route.output(),"discard",7))return 3;
        if(bytes::write_data(route.output(),nullptr,1)||route.finish()||route.finish())return 4;
    }
    if(!old_bytes())return 5;
    {
        SemanticArtifactOutput route("facts.bin",true);
        if(!route.open()||!bytes::write_data(route.output(),payload,sizeof(payload))||!old_bytes()||!route.finish()||route.finish()||route.open())return 6;
    }
    {
        SemanticArtifactOutput route("semantic.bin",false);
        if(!route.file_destination()||!route.open()||!bytes::write_report(route.output(),"semantic\n")||!route.finish())return 7;
    }
    {
        SemanticArtifactOutput route("",true);
        if(route.file_destination()||!route.open()||!bytes::write_report(route.output(),"empty\n")||!route.finish())return 8;
    }
    {
        SemanticArtifactOutput route("-",true);
        if(route.file_destination()||!route.open()||!bytes::write_data(route.output(),payload,sizeof(payload))||!route.finish())return 9;
    }
    return bytes::write_report(bytes::stdout_sink(),"alive\n")&&bytes::flush(bytes::stdout_sink())?42:10;
}
