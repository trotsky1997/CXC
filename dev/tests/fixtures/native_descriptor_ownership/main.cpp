// SPDX-License-Identifier: Apache-2.0
#include <cxc/system.h>

int main() {
    int dir=cx_sys_fs_open_dir(".");
    if (dir < 0) return 1;
    int a=cx_sys_fs_open_exclusive(dir,"source.bin");
    int b=cx_sys_fs_open_exclusive(dir,"target.bin");
    if (a < 3 || b < 3 || a == b) return 2;
    unsigned char x[1]={65}, y[1]={66}, z[1]={67}, w[1]={68};
    if (cx_sys_fs_write(a,x,1)!=1 || cx_sys_fs_write(b,y,1)!=1) return 3;
    int duplicate=cx_sys_fd_duplicate(a);
    if (duplicate < 3 || duplicate==a || duplicate==b) return 4;
    if ((cx_sys_fd_flags(duplicate)&1)!=1 || (cx_sys_fd_flags(b)&1)!=1) return 5;

    // Invalid source cannot close or redirect the existing destination.
    if (cx_sys_fd_replace(-1,b)!=-9 || (cx_sys_fd_flags(b)&1)!=1) return 6;
    if (cx_sys_fs_write(b,z,1)!=1) return 7;

    // A different destination is actually replaced atomically; backup
    // keeps CLOEXEC while destination now shares source's file offset.
    if (cx_sys_fd_replace(duplicate,b)!=b) return 8;
    if (cx_sys_fd_flags(b)!=0 || (cx_sys_fd_flags(duplicate)&1)!=1) return 9;
    if (cx_sys_fs_write(b,w,1)!=1) return 10;
    // Same valid descriptor is a no-op including its flags.
    if (cx_sys_fd_replace(duplicate,duplicate)!=duplicate || (cx_sys_fd_flags(duplicate)&1)!=1) return 11;

    const int old_b=b;
    if (cx_sys_fd_close_owned(&a)!=0 || a!=-1) return 12;
    if (cx_sys_fd_close_owned(&a)!=0 || a!=-1) return 13;
    if (cx_sys_fd_close_owned(&duplicate)!=0 || duplicate!=-1) return 14;
    if (cx_sys_fd_close_owned(&b)!=0 || b!=-1) return 15;
    if (cx_sys_fd_duplicate(old_b)!=-9 || cx_sys_fd_flags(old_b)!=-9) return 16;
    int invalid=-2;
    if (cx_sys_fd_close_owned(&invalid)!=-22 || invalid!=-2 ||
        cx_sys_fd_close_owned(nullptr)!=-22) return 17;

    int source=cx_sys_fs_open_read(dir,"source.bin");
    int target=cx_sys_fs_open_read(dir,"target.bin");
    unsigned char source_bytes[3]={0,0,0}, target_bytes[3]={0,0,0};
    if (source<3 || target<3 || cx_sys_fs_read(source,source_bytes,3)!=2 ||
        cx_sys_fs_read(target,target_bytes,3)!=2) return 18;
    if (source_bytes[0]!=65 || source_bytes[1]!=68 ||
        target_bytes[0]!=66 || target_bytes[1]!=67) return 19;
    if (cx_sys_fd_close_owned(&source)!=0 || source!=-1 ||
        cx_sys_fd_close_owned(&target)!=0 || target!=-1 ||
        cx_sys_fd_close_owned(&dir)!=0 || dir!=-1) return 20;
    return 42;
}
