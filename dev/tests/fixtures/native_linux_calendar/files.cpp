// SPDX-License-Identifier: Apache-2.0
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace fs=std::filesystem;

int files(){
    DIR* dir=::opendir("entries");
    if(!dir)return 10;
    const int fd=::dirfd(dir);
    if(fd<0 || ::fcntl(fd,F_GETFD)!=FD_CLOEXEC)return 11;
    unsigned dot=0,up=0,regular=0,child=0,link=0;
    errno=0;
    while(auto* e=::readdir(dir)){
        std::string name(e->d_name);
        if(name=="."){++dot;continue;}
        if(name==".."){++up;continue;}
        struct stat st{};
        if(::fstatat(fd,e->d_name,&st,AT_SYMLINK_NOFOLLOW) || st.st_ino!=e->d_ino)return 12;
        auto type=e->d_type;
        if(type==DT_UNKNOWN)type=S_ISDIR(st.st_mode)?DT_DIR:S_ISLNK(st.st_mode)?DT_LNK:DT_REG;
        if(type==DT_DIR && name=="child")++child;
        else if(type==DT_LNK && name=="alias")++link;
        else if(type==DT_REG && S_ISREG(st.st_mode))++regular;
        else return 13;
    }
    if(errno || ::closedir(dir) || ::fcntl(fd,F_GETFD)!=-1 || errno!=EBADF)return 14;
    if(dot!=1 || up!=1 || child!=1 || link!=1 || regular!=514)return 15;
    if(::opendir("missing") || errno!=ENOENT || ::opendir("entries/file") || errno!=ENOTDIR)return 16;
    return 0;
}
int perms(){
    const char* file="entries/file";
    fs::permissions(file,fs::perms::owner_all);
    if(fs::status(file).permissions()!=fs::perms::owner_all)return 20;
    auto add=fs::perms::group_exec;
    add|=fs::perms::others_exec;
    std::error_code ec;
    fs::permissions(file,add,fs::perm_options::add,ec);
    if(ec || unsigned(fs::status(file).permissions())!=0711)return 21;
    fs::permissions(file,fs::perms::others_exec,fs::perm_options::remove,ec);
    if(ec || unsigned(fs::status(file).permissions())!=0710)return 22;
    fs::permissions("entries/alias",fs::perms::none,fs::perm_options::replace|fs::perm_options::nofollow,ec);
    if(!ec || unsigned(fs::status(file).permissions())!=0710)return 23;
    fs::permissions("entries/alias",fs::perms::owner_read,ec);
    if(ec || unsigned(fs::status(file).permissions())!=0400)return 24;
    fs::permissions("absent",fs::perms::owner_all,ec);
    if(ec.value()!=ENOENT)return 25;
    try {fs::permissions("absent",fs::perms::owner_all);return 26;}
    catch(const fs::filesystem_error& ex){if(ex.code().value()!=ENOENT)return 27;}
#if !__STDC_HOSTED__
    fs::permissions(std::string("entries/file\0!",14),fs::perms::none,ec);
    if(ec.value()!=EINVAL || unsigned(fs::status(file).permissions())!=0400)return 28;
#endif
    fs::permissions("entries/child",fs::perms::owner_all);
    if(fs::status("entries/child").permissions()!=fs::perms::owner_all)return 29;
    char first[]="TMPDIR=entries/child",second[]="TMP=entries",invalid[]="TMPDIR=entries/file",missing[]="TMPDIR=missing";
    char* env[]={second,first,nullptr};
    auto saved=environ;
    environ=env;
    if(fs::temp_directory_path()!="entries/child")return 30;
    env[1]=invalid;
    if(!fs::temp_directory_path(ec).empty() || ec.value()!=ENOTDIR)return 31;
    env[1]=missing;
    if(!fs::temp_directory_path(ec).empty() || ec.value()!=ENOENT)return 32;
    env[1]=nullptr;
    if(fs::temp_directory_path(ec)!="entries" || ec)return 33;
    environ=saved;
    return 0;
}
int main(int argc,char** argv){
    if(argc==2 && std::string(argv[1])=="again")return 42;
    if(argc!=1)return 40;
    if(int rc=files())return rc;
    if(int rc=perms())return rc;
    char arg[]="again";
    char* args[]={argv[0],arg,nullptr};
    if(::execv("missing",args)!=-1 || errno!=ENOENT)return 41;
    ::execv(argv[0],args);
    return 44;
}
