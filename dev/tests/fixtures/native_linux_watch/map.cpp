// SPDX-License-Identifier: Apache-2.0
#include "cx/fs/mapped_file.hpp"
#include "cx/fs/mapped_write.hpp"
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

int main(){
    if(::sysconf(_SC_PAGE_SIZE)!=4096 || ::sysconf(_SC_PAGESIZE)!=4096)return 10;
    const int fd=::open("map",O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0 || ::ftruncate(fd,12289))return 11;
    errno=EACCES;
    if(::posix_fadvise(fd,0,256*1024,POSIX_FADV_WILLNEED) || errno!=EACCES)return 31;
    if(::posix_fadvise(-1,0,1024,POSIX_FADV_WILLNEED)!=EBADF || errno!=EACCES)return 32;
    if(::mmap(nullptr,0,PROT_READ,MAP_PRIVATE,fd,0)!=MAP_FAILED || errno!=EINVAL)return 12;
    if(::mmap(nullptr,1024,PROT_READ,MAP_PRIVATE,fd,1)!=MAP_FAILED || errno!=EINVAL)return 13;
    if(::mmap(nullptr,1,PROT_READ,MAP_PRIVATE,-1,0)!=MAP_FAILED || errno!=EBADF)return 14;
    void* address=::mmap(nullptr,8193,PROT_READ|PROT_WRITE,MAP_SHARED,fd,4096);
    if(address==MAP_FAILED)return 15;
    auto* data=static_cast<unsigned char*>(address);
    for(int i=0;i<8193;++i)data[i]=static_cast<unsigned char>(i*19+3);
    if(::msync(data+1,8192,MS_SYNC)!=-1 || errno!=EINVAL)return 16;
    if(::msync(data,8193,MS_SYNC) || ::munmap(data,8193))return 17;
    void* copy=::mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE,fd,4096);
    if(copy==MAP_FAILED)return 18;
    *static_cast<unsigned char*>(copy)=199;
    if(::munmap(copy,4096) || ::close(fd))return 19;
    auto opened=cx::fs::MappedFile::open("map");
    if(!opened || opened->size()!=12289)return 20;
    auto mapped=std::move(*opened);
    if(!opened->empty() || mapped.size()!=12289)return 21;
    auto view=mapped.bytes();
    for(unsigned i=0;i<12289;++i){
        const auto expected=i<4096?0:static_cast<unsigned char>((i-4096)*19+3);
        if(static_cast<unsigned char>(view[i])!=expected)return 22;
    }
    auto limited=cx::fs::MappedFile::open("map",12288);
    if(limited || limited.error()!=std::make_error_code(std::errc::file_too_large))return 23;
    auto missing=cx::fs::MappedFile::open("absent");
    if(missing || missing.error().value()!=ENOENT)return 24;
    auto region=cx::fs::MappedWrite::open("map",4089,4107);
    if(!region || region->size()!=4107)return 25;
    auto writer=std::move(*region);
    if(region->flush() || region->close())return 26;
    auto bytes=writer.bytes();
    bytes[0]=std::byte{15};
    bytes[4106]=std::byte{37};
    if(!writer.flush() || !writer.close() || writer.close())return 27;
    auto read=cx::fs::MappedFile::open("map");
    if(!read || read->bytes()[4089]!=std::byte{15} || read->bytes()[8195]!=std::byte{37})return 28;
    auto empty=cx::fs::MappedWrite::open("map",12289,0);
    if(!empty || !empty->empty() || !empty->flush() || !empty->close())return 29;
    auto beyond=cx::fs::MappedWrite::open("map",12289,1);
    if(beyond || beyond.error().kind()!=cx::fs::FileErrorCode::offset_out_of_range)return 30;
    return 42;
}
