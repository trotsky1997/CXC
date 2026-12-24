// SPDX-License-Identifier: Apache-2.0
#include "packet.h"
#include <cx/interpreter_io.h>

int main(void) {
    const unsigned char bytes[]={3,10,20,12};
    int value=packet_sum(bytes,sizeof bytes);
    if(value==42)cx_write_string("packet sum = 42\n");
    return value;
}

// Explicit alternative entry. It consumes exactly the caller's bounded stdin;
// JSON mode deliberately rejects input rather than borrowing protocol stdin.
int read_packet(void) {
    unsigned char bytes[4]={0};
    size_t count=cx_read_bytes(bytes,sizeof bytes);
    return packet_sum(bytes,count);
}
