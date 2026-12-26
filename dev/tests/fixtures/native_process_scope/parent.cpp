// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_process_linux.hpp"
#include <cstring>

int main(int argc,char** argv,char** envp) {
    using namespace cx::native;
    if(argc!=1||!argv||!envp||argv[argc])return 1;
    const char* const* environment=envp;
    std::size_t env_count=0;
    while(env_count<4&&environment[env_count])++env_count;
    if(env_count!=3||environment[env_count])return 2;
    const char executable[]="./child.app", normal[]="normal", signal[]="signal";
    const char spaced[]="two words", empty[]="", high[]={static_cast<char>(255),0};
    const char* args[]={executable,normal,spaced,empty,high,nullptr};
    std::size_t extents[]={sizeof(executable),sizeof(normal),sizeof(spaced),sizeof(empty),sizeof(high)};
    ComponentLaunchStage phase=ComponentLaunchStage::validation;
    int status=917;
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=0||
       phase!=ComponentLaunchStage::finished||status!=42)return 3;
    args[1]=signal;extents[1]=sizeof(signal);status=917;
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=0||
       phase!=ComponentLaunchStage::finished||status!=143)return 4;

    // A controlled truncated copy of the genuine child ELF passes the
    // selected prefix check but the kernel rejects the real execveat.
    const char truncated[]="./truncated.app";
    args[0]=truncated;extents[0]=sizeof(truncated);status=917;
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=0||
       phase!=ComponentLaunchStage::finished||status!=127)return 5;

    const char nonelf[]="./not-elf", linked[]="./linked-app", missing[]="./missing.app", nonexec[]="./not-executable";
    args[0]=nonelf;extents[0]=sizeof(nonelf);status=917;
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=-8||
       phase!=ComponentLaunchStage::executable||status!=917)return 6;
    args[0]=linked;extents[0]=sizeof(linked);
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=-40||
       phase!=ComponentLaunchStage::executable||status!=917)return 7;
    args[0]=missing;extents[0]=sizeof(missing);
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=-2||
       phase!=ComponentLaunchStage::executable||status!=917)return 8;
    args[0]=nonexec;extents[0]=sizeof(nonexec);
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=-22||
       phase!=ComponentLaunchStage::executable||status!=917)return 9;

    // Invalid shapes must fail before any open/fork, preserve prior status.
    args[0]=executable;extents[0]=sizeof(executable);
    const char embedded[]={'x',0,'y',0};args[1]=embedded;extents[1]=sizeof(embedded);
    if(run_interpreter_component(args,extents,5,environment,env_count,status,phase)!=-22||
       phase!=ComponentLaunchStage::validation||status!=917)return 10;
    args[1]=normal;extents[1]=sizeof(normal);
    if(run_interpreter_component(args,extents,0,environment,env_count,status,phase)!=-22||
       phase!=ComponentLaunchStage::validation||status!=917)return 11;
    if(run_interpreter_component(args,extents,5,environment,0,status,phase)!=-22||
       phase!=ComponentLaunchStage::validation||status!=917)return 12;
    if(run_interpreter_component(args,extents,5,environment,4097,status,phase)!=-22||
       phase!=ComponentLaunchStage::validation||status!=917)return 13;
    return 42;
}
