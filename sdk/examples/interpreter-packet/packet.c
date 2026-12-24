// SPDX-License-Identifier: Apache-2.0
#include "packet.h"
#include <cx/interpreter_io.h>

// A bounded local packet: one length byte followed by that many payload bytes.
// The stream owns its byte copy; it never opens a host file.
int packet_sum(const unsigned char* bytes, size_t size) {
    if(size==0 || size>256)return -1;
    uint64_t stream=cx_memory_stream_open(bytes,(uint64_t)size,0);
    unsigned char count=0;
    if(cx_memory_stream_read(stream,&count,1)!=1) {cx_memory_stream_close(stream);return -2;}
    if((size_t)count!=size-1) {cx_memory_stream_close(stream);return -3;}
    int sum=0;
    for(unsigned i=0;i<count;++i) {
        unsigned char byte=0;
        if(cx_memory_stream_read(stream,&byte,1)!=1) {cx_memory_stream_close(stream);return -4;}
        sum+=byte;
    }
    if(cx_memory_stream_tell(stream)!=(uint64_t)size) {cx_memory_stream_close(stream);return -5;}
    cx_memory_stream_close(stream);
    return sum;
}
