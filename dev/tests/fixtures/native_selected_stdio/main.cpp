// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cerrno>

// The witness alone obtains a second explicitly owned descriptor to exercise
// fdopen without closing a FILE's borrowed descriptor. No source SDK include.
static int duplicate_owned(int fd) noexcept {
    long result;
    asm volatile("syscall" : "=a"(result) : "a"(72L),"D"(long(fd)),"S"(1030L),"d"(3L)
                 : "rcx","r11","cc","memory");
    return int(result);
}
int main() {
    std::FILE* original=std::fopen("selected.bin","w+b");
    if(!original)return 1;
    if(std::fputs("AB",original)==EOF || std::fflush(original)!=0 || std::ftell(original)!=2)return 2;
    const int raw=duplicate_owned(fileno(original));
    if(raw<3 || std::fclose(original)!=0)return 3;
    if(fdopen(raw,"bad") || errno!=EINVAL)return 4;
    std::FILE* adopted=fdopen(raw,"w+b");
    if(!adopted || fileno(adopted)!=raw || std::ftell(adopted)!=2 || std::feof(adopted)||std::ferror(adopted))return 5;
    if(std::fputc('C',adopted)!='C' || std::fflush(nullptr)!=0)return 6;
    std::fpos_t end{};
    if(std::fgetpos(adopted,&end)!=0 || std::fseek(adopted,0,SEEK_SET)!=0)return 7;
    char bytes[5]{};
    if(std::fread(bytes,1,5,adopted)!=3 || bytes[0]!='A'||bytes[1]!='B'||bytes[2]!='C'||
       !std::feof(adopted)||std::ferror(adopted))return 8;
    if(std::fsetpos(adopted,&end)!=0 || std::ftell(adopted)!=3 || std::feof(adopted) ||
       std::fputc('D',adopted)!='D' || std::fclose(adopted)!=0)return 9;
    if(fdopen(-1,"r") || errno!=EBADF || fileno(nullptr)!=-1 || errno!=EBADF)return 10;
    char error_bytes[32]{};
    if(cx_strerror_r(EBADF,error_bytes,32)!=0 || error_bytes[0]!='B' || cx_strerror(EBADF)[0]!='B')return 11;
    std::perror("owned");
    original=std::fopen("selected.bin","rb");
    if(!original || std::fread(bytes,1,5,original)!=4 || bytes[0]!='A'||bytes[1]!='B'||
       bytes[2]!='C'||bytes[3]!='D'||!std::feof(original)||std::fclose(original)!=0)return 12;
    return 42;
}
