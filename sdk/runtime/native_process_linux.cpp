// SPDX-License-Identifier: Apache-2.0
#include "kernel.hpp"
#include "native_pinned_exec_linux.hpp"
namespace {
#include "native_descriptor_linux.hpp"
}
#include "include/cx/linux_wait_status.hpp"
#include "include/cx/native_process_linux.hpp"

namespace {
constexpr int invalid=-22, child_missing=-10;
constexpr std::size_t max_args=4096,max_environment=4096,max_arg_extent=131072,max_argv_extent=2*1024*1024;
bool valid_arguments(const char* const* argv,const std::size_t* extents,std::size_t count) noexcept {
    if(!argv||!extents||!count||count>max_args||argv[count])return false;
    std::size_t total=0;
    for(std::size_t n=0;n<count;++n) {
        const char* arg=argv[n];const std::size_t extent=extents[n];
        if(!arg||!extent||extent>max_arg_extent||extent>max_argv_extent-total||
           (n==0&&(extent<2||extent>4096))||arg[extent-1]!=0)return false;
        for(std::size_t i=0;i<extent-1;++i)if(!arg[i])return false;
        total+=extent;
    }
    return true;
}
bool valid_environment(const char* const* environment,std::size_t count) noexcept {
    if(!environment||count>max_environment||environment[count])return false;
    for(std::size_t i=0;i<count;++i)if(!environment[i])return false;
    return true;
}
}
namespace cx::native {
int run_interpreter_component(const char* const* argv,const std::size_t* extents,std::size_t count,
                              const char* const* environment,std::size_t environment_count,
                              int& exit_status,ComponentLaunchStage& phase) noexcept {
    phase=ComponentLaunchStage::validation;
    if(!valid_arguments(argv,extents,count)||!valid_environment(environment,environment_count))return invalid;
    phase=ComponentLaunchStage::executable;
    const long file=cxc_native_exec::open_pinned(-100,argv[0]);
    if(file<0)return cxc_native_descriptor::checked_descriptor_result(file);
    phase=ComponentLaunchStage::fork;
    const long pid=kernel(57);
    if(pid==0) {
        // All pointer arrays already exist before fork. Child does not
        // allocate, touch inherited FILE state, mutate environment or log.
        (void)cxc_native_exec::execute_pinned(file,argv,environment);
        (void)kernel(60,127);
        for(;;){}
    }
    (void)kernel(3,file); // close exactly once; no retry on Linux
    if(pid<0)return cxc_native_descriptor::checked_descriptor_result(pid);
    phase=ComponentLaunchStage::wait;
    int status=0;long waited;
    do { waited=kernel(61,pid,reinterpret_cast<long>(&status),0,0); } while(waited==-4);
    if(waited<0)return cxc_native_descriptor::checked_descriptor_result(waited);
    if(waited!=pid)return child_missing;
    exit_status=cx::rt::decode_linux_wait_status(status);
    phase=ComponentLaunchStage::finished;
    return 0;
}
}
