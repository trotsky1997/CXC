// SPDX-License-Identifier: Apache-2.0
#include "cxc_platform.h"
int main() {
    using namespace cxc_native_descriptor;
    // Actual task-owned source and descriptor capture, no injected EINTR.
    if(interrupted()!=-4 || invalid()!=-22)return 1;
    int closed=-1,bad=-2;
    if(close_owned(closed)!=0 || closed!=-1)return 2;
    if(close_owned(bad)!=invalid() || bad!=-2)return 3;
    if(duplicate_cloexec(-1)!=-9 || flags(-1)!=-9)return 4;
    if(cxc::Redirect::replace(-1,1))return 5;
    cxc::Capture capture;
    if(!capture.prepare())return 6;
    cxc::Redirect redirect;
    if(!redirect.start(capture))return 7;
    if(!cx::native::output_write(cx::native::standard_output(),"A",1) ||
       !cx::native::output_write(cx::native::standard_error(),"B",1))return 8;
    if(!redirect.restore())return 9;
    if(redirect.original[0]!=-1 || redirect.original[1]!=-1)return 10;
    if(std::fseek(capture.out,0,SEEK_SET) || std::fseek(capture.err,0,SEEK_SET))return 11;
    char output[2]={0,0},error[2]={0,0};
    if(std::fread(output,1,2,capture.out)!=1 || output[0]!='A' ||
       std::fread(error,1,2,capture.err)!=1 || error[0]!='B')return 12;
    return 42;
}
