#include <cx/interpreter_io.h>
int main() {
    unsigned char source[3]={1,2,3},output[8]={};
    const uint64_t handle=cx_memory_stream_open(source,3,1);
    source[0]=99;
    if(cx_memory_stream_read(handle,output,2)!=2 || output[0]!=1 || output[1]!=2)return 1;
    if(cx_memory_stream_seek(handle,2,2)!=5)return 2;
    if(cx_memory_stream_write(handle,source,1)!=1)return 3;
    if(cx_memory_stream_seek(handle,0,0)!=0)return 4;
    if(cx_memory_stream_read(handle,output,8)!=6)return 5;
    if(output[2]!=3 || output[3]!=0 || output[4]!=0 || output[5]!=99)return 6;
    if(cx_memory_stream_tell(handle)!=6 || cx_memory_stream_read(handle,output,1)!=0)return 7;
    return cx_memory_stream_close(handle)==0?42:8;
}
