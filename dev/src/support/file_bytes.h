// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#include <cstdio>
#else
#include <cx/stdio.hpp>
#endif
#include <cstdint>
#include <cstddef>
#include <vector>
#include <limits>

namespace cxc::support::file_bytes {
enum class Status { ok, open_failed, size_failed, read_failed, write_failed, close_failed };
// Real FILE ownership only; early failures close once, successful callers
// explicitly check close. A borrowed output sink never owns this FILE.
class Owner {
    std::FILE* file_=nullptr;
public:
    Owner(const char* path,const char* mode):file_(std::fopen(path,mode)){}
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    ~Owner(){if(file_)(void)std::fclose(file_);}
    explicit operator bool()const noexcept{return file_!=nullptr;}
    std::FILE* get()const noexcept{return file_;}
    bool close()noexcept {
        if(!file_)return false;
        std::FILE* file=file_;file_=nullptr;
        return std::fclose(file)==0;
    }
};
inline int seek(std::FILE* file,long long offset,int whence) {
#if !__STDC_HOSTED__
    return ::cx_fseek64(file,offset,whence);
#elif defined(_WIN32)
    return ::_fseeki64(file,offset,whence);
#else
    return ::fseeko(file,static_cast<off_t>(offset),whence);
#endif
}
inline long long tell(std::FILE* file) {
#if !__STDC_HOSTED__
    return ::cx_ftell64(file);
#elif defined(_WIN32)
    return ::_ftelli64(file);
#else
    return static_cast<long long>(::ftello(file));
#endif
}
inline Status write(const char* path,const void* bytes,std::size_t count) {
    if(!bytes&&count)return Status::write_failed;
    Owner file(path,"wb");
    if(!file)return Status::open_failed;
    const bool written=!count||std::fwrite(bytes,1,count,file.get())==count;
    const bool closed=file.close();
    if(!written)return Status::write_failed;
    return closed?Status::ok:Status::close_failed;
}
// Actual object-file scope is byte-exact, seekable, size-bounded; no
// arbitrary stream/range ingestion. Commit only after complete read/close.
inline constexpr uint64_t max_object_bytes=0xffffffffULL;
inline Status read(const char* path,std::vector<uint8_t>& output,uint64_t maximum=max_object_bytes) {
    Owner file(path,"rb");
    if(!file)return Status::open_failed;
    if(seek(file.get(),0,SEEK_END)!=0)return Status::size_failed;
    const long long length=tell(file.get());
    if(length<0||static_cast<uint64_t>(length)>maximum||
       static_cast<uint64_t>(length)>std::numeric_limits<std::size_t>::max())return Status::size_failed;
    std::vector<uint8_t> staging(static_cast<std::size_t>(length));
    if(seek(file.get(),0,SEEK_SET)!=0||
       (length&&std::fread(staging.data(),1,static_cast<std::size_t>(length),file.get())!=static_cast<std::size_t>(length))||
       std::ferror(file.get()))return Status::read_failed;
    if(!file.close())return Status::close_failed;
    output.swap(staging);return Status::ok;
}
}
