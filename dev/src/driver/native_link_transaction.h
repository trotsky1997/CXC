// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#if __STDC_HOSTED__
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__wasm__)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace driver {
// Stage in an exclusively created sibling directory, so publication is a
// same-filesystem rename. Retain a hard link to an existing regular output
// until both the executable and its optional facts have been published.
class NativeLinkTransactionFile {
    std::string destination_,directory_,stage_,backup_;
    bool previous_=false,installed_=false,committed_=false;
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__wasm__)
    struct stat identity_{};
#endif
public:
    NativeLinkTransactionFile()=default;
    NativeLinkTransactionFile(const NativeLinkTransactionFile&)=delete;
    NativeLinkTransactionFile& operator=(const NativeLinkTransactionFile&)=delete;
    ~NativeLinkTransactionFile() {
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__wasm__)
        if(installed_&&!committed_) {
            // Preserve the backup if a concurrent external mutation makes
            // restoration impossible; never destroy the only older copy.
            if(previous_ && std::rename(backup_.c_str(),destination_.c_str())!=0) return;
            if(!previous_) std::remove(destination_.c_str());
        }
        if(!stage_.empty()) std::remove(stage_.c_str());
        if(!backup_.empty()) std::remove(backup_.c_str());
        if(!directory_.empty()) rmdir(directory_.c_str());
#endif
    }
    bool prepare(const std::string& path,std::string& error) {
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__wasm__)
        destination_=path;
        if(lstat(path.c_str(),&identity_)==0) {
            if(!S_ISREG(identity_.st_mode)) {error="native link output is not a regular file: "+path;return false;}
            previous_=true;
        } else if(errno!=ENOENT) {error="cannot inspect native link output: "+path;return false;}
        const auto slash=path.find_last_of('/');
        const auto parent=slash==std::string::npos?std::string("."):path.substr(0,slash+1);
        const std::string pattern=parent+"/.cxc-link-XXXXXX";
        std::vector<char> name(pattern.begin(),pattern.end());name.push_back('\0');
        if(!mkdtemp(name.data())) {error="cannot create native link staging directory for "+path;return false;}
        directory_=name.data();stage_=directory_+"/new";backup_=directory_+"/previous";
        if(previous_ && ::link(path.c_str(),backup_.c_str())!=0) {
            error="cannot retain previous native link output: "+path;return false;
        }
        return true;
#else
        (void)path;error="native link transaction unavailable on this host";return false;
#endif
    }
    const std::string& stage() const {return stage_;}
    bool publish(std::string& error) {
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__wasm__)
        struct stat now{};
        const int status=lstat(destination_.c_str(),&now);
        if((previous_ && (status!=0 || now.st_dev!=identity_.st_dev || now.st_ino!=identity_.st_ino)) ||
           (!previous_ && (status==0 || errno!=ENOENT))) {
            error="native link output changed during transaction: "+destination_;return false;
        }
        if(std::rename(stage_.c_str(),destination_.c_str())!=0) {
            error="cannot publish native link output: "+destination_;return false;
        }
        installed_=true;return true;
#else
        error="native link transaction unavailable on this host";return false;
#endif
    }
    void commit() {committed_=true;}
};
}
#else
#include "driver/native_output_transaction.h"
#include <cx/errno.hpp>
#include <cx/filesystem_path_native.hpp>

namespace driver {
// One private sibling for each payload. An existing output is retained
// by inode until every participating publication has succeeded. As with
// NativeOutputTransaction, the caller owns the non-racing directory.
class NativeLinkTransactionFile {
    NativeOutputTransaction image_{""};
    NativeOutputTransaction backup_{""};
    cx_fs_info original_{}, replacement_{};
    bool previous_=false, prepared_=false, installed_=false, committed_=false;

    static int inspect(const std::string& path, cx_fs_info& info) noexcept {
        return cx_fs_status(path.c_str(),path.size(),false,&info);
    }
    static bool same(const std::string& path, const cx_fs_info& expected) noexcept {
        cx_fs_info actual{};
        return inspect(path,actual)==0 && actual.type==CX_FS_REGULAR &&
               actual.device==expected.device && actual.inode==expected.inode;
    }
public:
    NativeLinkTransactionFile()=default;
    NativeLinkTransactionFile(const NativeLinkTransactionFile&)=delete;
    NativeLinkTransactionFile& operator=(const NativeLinkTransactionFile&)=delete;
    ~NativeLinkTransactionFile() noexcept {
        if(!installed_||committed_)return;
        const auto& path=image_.target_;
        if(!previous_) {
            if(same(path,replacement_))
                (void)cx::native::remove_capture_file(path.c_str(),path.size()+1);
        } else if(!same(path,replacement_)||!same(backup_.staged_,original_)||!backup_.publish_file()) {
            // Never unlink the last older copy on a failed rollback.
            backup_.staged_.clear();
            backup_.directory_.clear();
        }
    }
    bool prepare(const std::string& path,std::string& error) {
        if(!image_.target_.empty()||path.empty()||path.size()>=cx::native::capture_path_max_extent) {
            error="invalid native link output";return false;
        }
        const int status=inspect(path,original_);
        if(status==0) {
            if(original_.type!=CX_FS_REGULAR) {
                error="native link output is not a regular file: "+path;return false;
            }
            previous_=true;
        } else if(status!=CX_ENOENT) {
            error="cannot inspect native link output: "+path;return false;
        }
        image_.target_=path;
        if(!image_.reserve()) {error="cannot create native link staging directory for "+path;return false;}
        if(previous_) {
            backup_.target_=path;
            if(!backup_.reserve()||cx::native::retain_output_backup(path.c_str(),path.size()+1,
                backup_.staged_.c_str(),backup_.staged_.size()+1)!=0||!same(backup_.staged_,original_)) {
                error="cannot retain previous native link output: "+path;return false;
            }
        }
        prepared_=true;
        return true;
    }
    const std::string& stage() const {return image_.staged_;}
    bool publish(std::string& error) {
        const auto& path=image_.target_;
        cx_fs_info now{};
        if(!prepared_||installed_||committed_||
           (previous_?(!same(path,original_)||!same(backup_.staged_,original_)):inspect(path,now)!=CX_ENOENT)) {
            error="native link output changed during transaction: "+path;return false;
        }
        if(inspect(stage(),replacement_)!=0||replacement_.type!=CX_FS_REGULAR||!image_.publish_file()) {
            error="cannot publish native link output: "+path;return false;
        }
        installed_=true;
        return true;
    }
    void commit() {if(installed_)committed_=true;}
};
}
#endif
