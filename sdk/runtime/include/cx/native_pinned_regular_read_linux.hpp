// SPDX-License-Identifier: Apache-2.0
#pragma once
#if !defined(__linux__) || !defined(__x86_64__)
#error "pinned regular read requires Linux x64"
#endif
namespace cx::native {
using pinned_size=__SIZE_TYPE__;
struct PinnedReadMetadata {
    unsigned long device=0,inode=0;
    long size=0;
    bool executable=false; // any execute mode bit of the actual regular inode
};
struct PinnedReadWork {
    unsigned long long path_probes=0,bytes=0;
};
// Explicit counted single component, trailing NUL not in extent. Raw
// negative Linux errors; no ambient errno or public descriptor.
class PinnedReadDirectory {
    int fd_=-1;
    friend class PinnedRegularRead;
    void clear() noexcept;
public:
    PinnedReadDirectory() noexcept=default;
    ~PinnedReadDirectory() noexcept;
    PinnedReadDirectory(const PinnedReadDirectory&)=delete;
    PinnedReadDirectory& operator=(const PinnedReadDirectory&)=delete;
    PinnedReadDirectory(PinnedReadDirectory&&) noexcept;
    PinnedReadDirectory& operator=(PinnedReadDirectory&&) noexcept;
    bool valid() const noexcept{return fd_>=0;}
    int root(PinnedReadWork&) noexcept;
    int cwd(PinnedReadWork&) noexcept;
    int child(const PinnedReadDirectory&,const char*,pinned_size,PinnedReadWork&) noexcept;
};
class PinnedRegularRead {
    int path_=-1,file_=-1;
    PinnedReadMetadata meta_{};
    pinned_size consumed_=0;
    bool finished_=false;
    void clear() noexcept;
public:
    PinnedRegularRead() noexcept=default;
    ~PinnedRegularRead() noexcept;
    PinnedRegularRead(const PinnedRegularRead&)=delete;
    PinnedRegularRead& operator=(const PinnedRegularRead&)=delete;
    PinnedRegularRead(PinnedRegularRead&&) noexcept;
    PinnedRegularRead& operator=(PinnedRegularRead&&) noexcept;
    bool pinned()const noexcept{return path_>=0||file_>=0;}
    bool readable()const noexcept{return file_>=0;}
    const PinnedReadMetadata& metadata()const noexcept{return meta_;}
    // Pin and inspect regular leaf only; no readable handle yet.
    int pin(const PinnedReadDirectory&,const char*,pinned_size,PinnedReadWork&) noexcept;
    // Reopen own pin, compare regular dev/inode, check post-open bound.
    // Never reopen caller path; refreshed metadata includes actual execute bits.
    // -27 denotes extent above max_bytes.
    int open(pinned_size max_bytes,PinnedReadWork&) noexcept;
    // Can be a prefix (driver ELF64) or the complete bounded extent.
    // Caller must discard any partially filled buffer on error.
    int read_exact(void*,pinned_size,PinnedReadWork&) noexcept;
    // Requires complete observed extent. One extra read detects growth.
    int finish(PinnedReadWork&) noexcept;
};
// Dedicated current image check, not general path stat.
int pinned_read_current_image(const PinnedReadMetadata&,PinnedReadWork&) noexcept;
}
