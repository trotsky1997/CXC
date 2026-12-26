#include <cxc/system.h>
int main(){
    int d=cx_sys_fs_open_dir(".");
    if(d<0)return 1;
    unsigned char b[64];
    const unsigned char text[3]={42,0,255};
    if(cx_sys_fs_open_read(d,"../x")!=-22)return 2;
    int fd=cx_sys_fs_open_exclusive(d,"temporary");
    if(fd<0)return 3;
    if(cx_sys_fs_open_exclusive(d,"temporary")!=-17)return 4;
    if(cx_sys_fs_write(fd,text,3)!=3||cx_sys_fs_sync(fd)!=0||cx_sys_fs_close(fd)!=0)return 5;
    if(cx_sys_fs_rename(d,"temporary","result")!=0||cx_sys_fs_sync(d)!=0)return 6;
    fd=cx_sys_fs_open_read(d,"result");if(fd<0)return 7;
    if(cx_sys_fs_read(fd,b,64)!=3||b[0]!=42||b[1]!=0||b[2]!=255)return 8;
    if(cx_sys_fs_read(fd,b,1)!=0||cx_sys_fs_close(fd)!=0)return 9;
    if(cx_sys_fs_unlink(d,"result")!=0||cx_sys_fs_open_read(d,"result")!=-2)return 10;
    if(cx_sys_fs_open_read(d,"linked")!=-40)return 11;
    const char* duplicate[]={"TASK=one","TASK=two",nullptr};
    b[0]=77;if(cx_sys_env_get(duplicate,"TASK",b,64)!=-22||b[0]!=77)return 12;
    const char* env[]={"TASK=42","EMPTY="};
    int status,signal;unsigned captured;
    if(cx_sys_run_task(d,"child","literal",env,2,b,64,&status,&signal,&captured)!=0||
       status!=42||signal!=0||captured!=3||b[0]!=42||b[1]!=0||b[2]!=255)return 13;
    if(cx_sys_run_task(d,"missing",nullptr,env,2,b,64,&status,&signal,&captured)!=-2)return 14;
    if(cx_sys_run_task(d,"child","literal",env,2,b,1,&status,&signal,&captured)!=-75)return 15;
    if(cx_sys_fs_close(d)!=0)return 16;
    return 42;
}
