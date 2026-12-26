#include "support/utf8_prefix_length.h"
int main() {
    unsigned char ascii[4]={0x41,0,0,0};
    unsigned char two[4]={0xc2,0x80,0,0};
    unsigned char three[4]={0xe0,0xa0,0x80,0};
    unsigned char four[4]={0xf4,0x8f,0xbf,0xbf};
    unsigned char surrogate[4]={0xed,0xa0,0x80,0};
    unsigned char overlong[4]={0xc0,0x80,0,0};
    unsigned char out_of_range[4]={0xf4,0x90,0x80,0x80};
    unsigned char continuation[4]={0xe1,0x80,0x40,0};
    if(utf8_prefix_length(ascii,1u)!=1u)return 1;
    if(utf8_prefix_length(two,2u)!=2u)return 2;
    if(utf8_prefix_length(three,3u)!=3u)return 3;
    if(utf8_prefix_length(four,4u)!=4u)return 4;
    if(utf8_prefix_length(surrogate,3u)!=0u)return 5;
    if(utf8_prefix_length(overlong,2u)!=0u)return 6;
    if(utf8_prefix_length(out_of_range,4u)!=0u)return 7;
    if(utf8_prefix_length(continuation,3u)!=0u)return 8;
    if(utf8_prefix_length(four,3u)!=0u)return 9;
    if(utf8_prefix_length(ascii,0u)!=0u)return 10;
    if(utf8_prefix_length(ascii,5u)!=0u)return 11;
    return 42;
}
