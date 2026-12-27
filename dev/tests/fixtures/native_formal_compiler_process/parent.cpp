// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_formal_process_linux.hpp"
#include "../../../../sdk/runtime/include/cx/native_process_linux.hpp"
#include <cstring>
using namespace cx::native;
int run(const char* const* argv,std::size_t count,FormalCompilerOutputDirectory& dir,FormalCompilerCapture role,int& status,FormalCompilerLaunchStage& phase){
    std::size_t extents[32]{};
    if(count>32)return -22;
    for(std::size_t i=0;i<count;++i)extents[i]=std::strlen(argv[i])+1;
    return run_formal_compiler(argv,extents,count,dir,role,status,phase);
}
int main(int argc,char** args){
    if(argc!=19)return 1;
    const char* compiler=args[1];const char* prefix=args[2];
    const char* good=args[3];const char* bad=args[4];const char* truncated_dir=args[5];
    const char* valid_source=args[6];const char* invalid_source=args[7];
    const char* good_object=args[8];const char* bad_object=args[9];
    const char* sysroot=args[10];const char* linked=args[11];const char* missing=args[12];const char* truncated=args[13];
    const char* exit_dir=args[14];const char* exit_image=args[15];
    const char* signal_dir=args[16];const char* signal_image=args[17];const char* bad_pie=args[18];
    FormalCompilerOutputDirectory owned,negative,duplicate,invalid;
    if(create_formal_compiler_output(good,std::strlen(good)+1,owned)!=0)return 2;
    if(create_formal_compiler_output(good,std::strlen(good)+1,duplicate)>=0)return 3;
    if(create_formal_compiler_output("./bad",6,invalid)>=0)return 4;
    if(create_formal_compiler_output(bad,std::strlen(bad)+1,negative)!=0)return 5;
    int status=-99;FormalCompilerLaunchStage phase=FormalCompilerLaunchStage::validation;
    const char* version[]={compiler,"--backend=native","--version","--json",nullptr};
    const char* clean_env[]={nullptr};
    std::size_t version_extents[]={std::strlen(compiler)+1,17,10,7};
    ComponentLaunchStage legacy_phase=ComponentLaunchStage::validation;
    if(run_interpreter_component(version,version_extents,4,clean_env,0,status,legacy_phase)!=-8||
       status!=-99||legacy_phase!=ComponentLaunchStage::executable)return 21;
    if(run(version,4,owned,FormalCompilerCapture::version,status,phase)!=0||status!=0||phase!=FormalCompilerLaunchStage::finished)return 6;
    status=-99;
    if(run(version,4,owned,FormalCompilerCapture::version,status,phase)>=0||status!=-99||phase!=FormalCompilerLaunchStage::capture)return 7;
    const char* inspect[]={compiler,"sdk","inspect","--root",prefix,"--target","linux-x64","--json","--component","freestanding-runtime",nullptr};
    if(run(inspect,10,owned,FormalCompilerCapture::sdk,status,phase)!=0||status!=0||phase!=FormalCompilerLaunchStage::finished)return 8;
    const char* valid[]={compiler,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",sysroot,"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0","-c",valid_source,"-o",good_object,nullptr};
    if(run(valid,15,owned,FormalCompilerCapture::compiler,status,phase)!=0||status!=0||phase!=FormalCompilerLaunchStage::finished)return 9;
    const char* invalid_compile[]={compiler,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",sysroot,"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0","-c",invalid_source,"-o",bad_object,nullptr};
    if(run(invalid_compile,15,negative,FormalCompilerCapture::compiler,status,phase)!=0||status==0||phase!=FormalCompilerLaunchStage::finished)return 10;
    status=-99;
    const char* link_args[]={linked,"--backend=native","--version","--json",nullptr};
    if(run(link_args,4,negative,FormalCompilerCapture::version,status,phase)>=0||status!=-99||phase!=FormalCompilerLaunchStage::executable)return 11;
    const char* missing_args[]={missing,"--backend=native","--version","--json",nullptr};
    if(run(missing_args,4,negative,FormalCompilerCapture::version,status,phase)>=0||status!=-99||phase!=FormalCompilerLaunchStage::executable)return 12;
    std::size_t extents[]={std::strlen(compiler)+1,16,10,7};
    if(run_formal_compiler(version,extents,4,negative,FormalCompilerCapture::version,status,phase)>=0||status!=-99||phase!=FormalCompilerLaunchStage::validation)return 13;
    const char* wrong[]={compiler,"--backend=native","--version","--json",nullptr};
    if(run(wrong,4,negative,FormalCompilerCapture::compiler,status,phase)>=0||status!=-99||phase!=FormalCompilerLaunchStage::validation)return 14;
    FormalCompilerOutputDirectory exec_failure;
    if(create_formal_compiler_output(truncated_dir,std::strlen(truncated_dir)+1,exec_failure)!=0)return 15;
    const char* truncated_args[]={truncated,"--backend=native","--version","--json",nullptr};
    if(run(truncated_args,4,exec_failure,FormalCompilerCapture::version,status,phase)!=-8||status!=-99||phase!=FormalCompilerLaunchStage::exec)return 16;
    const char* bad_pie_args[]={bad_pie,"--backend=native","--version","--json",nullptr};
    if(run(bad_pie_args,4,negative,FormalCompilerCapture::version,status,phase)!=-8||status!=-99||phase!=FormalCompilerLaunchStage::executable)return 17;
    FormalCompilerOutputDirectory ordinary_exit,signaled;
    if(create_formal_compiler_output(exit_dir,std::strlen(exit_dir)+1,ordinary_exit)!=0||
       create_formal_compiler_output(signal_dir,std::strlen(signal_dir)+1,signaled)!=0)return 18;
    const char* normal127[]={exit_image,"--backend=native","--version","--json",nullptr};
    if(run(normal127,4,ordinary_exit,FormalCompilerCapture::version,status,phase)!=0||status!=127||phase!=FormalCompilerLaunchStage::finished)return 19;
    const char* terminated[]={signal_image,"--backend=native","--version","--json",nullptr};
    if(run(terminated,4,signaled,FormalCompilerCapture::version,status,phase)!=0||status!=143||phase!=FormalCompilerLaunchStage::signaled)return 20;
    return 42;
}
