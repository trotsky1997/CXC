#include <cx/interpreter_io.hpp>
int main() {
    unsigned char bytes[5]={};
    auto count=cx_read_bytes(bytes,5);
    if(cx_write_bytes(bytes,count)!=count)return 1;
    return count==5?42:2;
}
