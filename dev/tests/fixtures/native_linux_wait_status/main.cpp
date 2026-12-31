#include <cx/linux_wait_status.hpp>
int main() {
    if(cx::rt::decode_linux_wait_status(0)!=0)return 1;
    if(cx::rt::decode_linux_wait_status(256)!=1)return 2;
    if(cx::rt::decode_linux_wait_status(10752)!=42)return 3;
    if(cx::rt::decode_linux_wait_status(65280)!=255)return 4;
    if(cx::rt::decode_linux_wait_status(9)!=137)return 5;
    if(cx::rt::decode_linux_wait_status(139)!=139)return 6;
    if(cx::rt::decode_linux_wait_status(126)!=254)return 7;
    if(cx::rt::decode_linux_wait_status(127)!=2)return 8;
    if(cx::rt::decode_linux_wait_status(4991)!=2)return 9;
    if(cx::rt::decode_linux_wait_status(65535)!=2)return 10;
    if(cx::rt::decode_linux_wait_status(-1)!=2)return 11;
    return 42;
}
