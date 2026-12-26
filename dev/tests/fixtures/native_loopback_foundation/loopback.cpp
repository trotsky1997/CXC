#include <cxc/network.h>
int main(){
    unsigned port=0,ready=9;
    if(cx_net_connect(-1,0)!=-22)return 1;
    int listener=cx_net_listen(&port);
    if(listener<0||port==0||port>65535)return 2;
    if(cx_net_wait(listener,1,0,false,&ready)!=0||ready!=0)return 3;
    if(cx_net_accept(listener,1)!=-110)return 4;
    if(cx_net_wait(listener,1,2000,true,&ready)!=-125||ready!=0)return 5;
    int client=cx_net_connect(listener,1000);
    if(client<0)return 6;
    if(cx_net_wait(listener,1,1000,false,&ready)!=0||ready!=1)return 7;
    int server=cx_net_accept(listener,1000);
    if(server<0)return 8;
    unsigned char received[64];const unsigned char body[3]={42,0,255};
    if(cx_net_recv(server,received,3)!=-11)return 9;
    if(cx_net_send(client,body,65)!=-22)return 10;
    if(cx_net_wait(client,2,1000,false,&ready)!=0||ready!=2)return 11;
    if(cx_net_send(client,body,3)!=3)return 12;
    if(cx_net_wait(server,1,1000,false,&ready)!=0||ready!=1)return 13;
    unsigned got=0;
    while(got<3){int n=cx_net_recv(server,received+got,3-got);if(n<=0)return 14;got+=unsigned(n);}
    if(received[0]!=42||received[1]!=0||received[2]!=255)return 15;
    if(cx_net_shutdown_write(client)!=0)return 16;
    if(cx_net_wait(server,1,1000,false,&ready)!=0||ready!=1)return 17;
    if(cx_net_recv(server,received,3)!=0)return 18;
    if(cx_net_send(server,body,3)!=3)return 19;
    // Do not consume the reply until both write halves are closed:
    // a terminal locally owned socket may still have queued bytes.
    if(cx_net_shutdown_write(server)!=0)return 23;
    if(cx_net_wait(client,1,1000,false,&ready)!=0||ready!=1)return 20;
    got=0;
    while(got<3){int n=cx_net_recv(client,received+got,3-got);if(n<=0)return 21;got+=unsigned(n);}
    if(received[0]!=42||received[1]!=0||received[2]!=255)return 22;
    received[0]=77;
    if(cx_net_wait(client,1,1000,false,&ready)!=0||ready!=1||cx_net_recv(client,received,3)!=0||received[0]!=77)return 24;
    if(cx_net_close(server)!=0||cx_net_close(client)!=0||cx_net_close(listener)!=0)return 25;
    if(cx_net_recv(client,received,1)>=0||received[0]!=77)return 26;
    return 42;
}
