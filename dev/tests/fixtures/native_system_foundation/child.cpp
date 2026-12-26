#include <cxc/system.h>
int main(int argc,char** argv,char** envp){
    unsigned char text[64];
    if(argc!=2||argv[1][0]!='l')return 1;
    if(cx_sys_env_get(envp,"TASK",text,64)!=2||text[0]!='4'||text[1]!='2')return 2;
    if(cx_sys_env_get(envp,"EMPTY",text,64)!=0)return 3;
    if(cx_sys_env_get(envp,"PARENT_ONLY",text,64)!=-2)return 4;
    const unsigned char bytes[3]={42,0,255};
    if(cx_sys_fs_write(1,bytes,3)!=3)return 5;
    return 42;
}
