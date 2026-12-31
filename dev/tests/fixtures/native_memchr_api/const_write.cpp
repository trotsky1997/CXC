#include <cstring>
int invalid() {
    const char data[2]={'a','b'};
    *static_cast<const char*>(std::memchr(data,'a',2))='x';
    return data[0];
}
