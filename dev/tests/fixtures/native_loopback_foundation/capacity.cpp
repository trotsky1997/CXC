#include <cxc/network.h>
int main(){
    unsigned port=0;
    int listener=cx_net_listen(&port);
    if(listener<0||port==0)return 1;
    int clients[32],servers[32];
    for(unsigned i=0;i<32;++i){
        clients[i]=cx_net_connect(listener,1000);
        if(clients[i]<0)return 2;
        servers[i]=cx_net_accept(listener,1000);
        if(servers[i]<0)return 3;
    }
    // The 65th connection must be closed when the registry is full.
    if(cx_net_connect(listener,1000)!=-24)return 4;
    if(cx_net_close(listener)!=0)return 5;
    for(unsigned i=0;i<32;++i)
        if(cx_net_close(clients[i])!=0||cx_net_close(servers[i])!=0)return 6;
    listener=cx_net_listen(&port);if(listener<0)return 7;
    int c=cx_net_connect(listener,1000),s=cx_net_accept(listener,1000);
    if(c<0||s<0)return 8;
    unsigned char b[1]={77};
    // A live listener cannot use the terminal connection exception.
    if(cx_net_recv(listener,b,1)>=0||b[0]!=77)return 9;
    if(cx_net_close(c)!=0||cx_net_close(s)!=0||cx_net_close(listener)!=0)return 10;
    return 42;
}
