// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_platform_linux.hpp"
#include <cstdio>
#include <cstring>

int main() {
    using namespace cx::native;
    char executable[8192];
    const long bytes=read_executable_path(executable,sizeof(executable));
    if(bytes<=0||bytes>=static_cast<long>(sizeof(executable)))return 1;
    executable[bytes]=0;
    if(is_executable(executable,static_cast<std::size_t>(bytes)+1)!=1)return 2;
    const char linked[]="linked-app", nonexec[]="not-executable", directory[]="capture-dir";
    if(is_executable(linked,sizeof(linked))!=1)return 3;
    if(is_executable(nonexec,sizeof(nonexec))!=-13)return 4;
    if(is_executable(directory,sizeof(directory))!=0)return 5;
    const char missing[]="missing-app";
    if(is_executable(missing,sizeof(missing))!=-2)return 6;

    // Direct task-child descriptor only; leave the parent's stdin alone.
    // The next exclusive open must duplicate fd 0 and return >=3 CLOEXEC.
    int owned_stdin=0;
    if(close_capture(owned_stdin)!=0||owned_stdin!=-1)return 7;
    const char capture[]="capture-dir/capture.bin";
    int fd=open_capture(capture,sizeof(capture));
    if(fd<3)return 8;
    FILE* output=::fdopen(fd,"w+b");
    if(!output){(void)close_capture(fd);return 9;}
    const char contents[4]={'A','\0','B','\n'};
    if(::fwrite(contents,1,4,output)!=4||::fflush(output)!=0||::fseek(output,0,SEEK_SET)!=0)return 10;
    char read[4];if(::fread(read,1,4,output)!=4||::memcmp(read,contents,4)!=0)return 11;
    if(::fclose(output)!=0)return 12;
    if(open_capture(capture,sizeof(capture))!=-17)return 13;
    if(remove_capture_directory(directory,sizeof(directory))!=-39)return 14;
    if(remove_capture_file(capture,sizeof(capture))!=0||remove_capture_file(capture,sizeof(capture))!=-2)return 15;
    if(remove_capture_directory(directory,sizeof(directory))!=0)return 16;

    const char malformed[4]={'x','\0','z','\0'}, bad_end[2]={'x','y'};
    if(open_capture(malformed,sizeof(malformed))!=-22||open_capture(bad_end,sizeof(bad_end))!=-22||
       open_capture(malformed,4097)!=-22||is_executable(nullptr,0)!=-22||
       remove_capture_file(malformed,sizeof(malformed))!=-22||read_executable_path(nullptr,1)!=-22||
       read_executable_path(executable,0)!=-22||read_executable_path(executable,8193)!=-22)return 17;
    return 42;
}
