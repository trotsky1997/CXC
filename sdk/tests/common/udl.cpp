constexpr unsigned long long operator""_bytes (unsigned long long n) {return n*8;}
static_assert(0o7'77_bytes==4088);
int main(){return 0O52_bytes != 336 || 0o7'77_bytes != 4088 || 0xFF_bytes!=2040;}
