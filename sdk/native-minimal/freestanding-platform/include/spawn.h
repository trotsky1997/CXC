// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/types.h>
#include <cerrno>
#include <cstdlib>
#include <cx/native_spawn_actions.hpp>

// Selected Linux C++ sources use the default spawn attributes only.
struct posix_spawnattr_t;
struct posix_spawn_file_actions_t {
    cx::native::spawn_detail::action* head;
    cx::native::spawn_detail::action* tail;
};
namespace cx::native::spawn_detail {
inline int append(posix_spawn_file_actions_t* actions,operation op,int fd,int argument,
                  unsigned mode,const char* path) noexcept {
    if(!actions)return EINVAL;
    auto* node=static_cast<action*>(std::malloc(sizeof(action)));
    if(!node)return ENOMEM;
    node->path=nullptr;
    if(path) {
        size_t count=0;
        while(path[count])++count;
        node->path=static_cast<char*>(std::malloc(count+1));
        if(!node->path){std::free(node);return ENOMEM;}
        for(size_t i=0;i<=count;++i)node->path[i]=path[i];
    }
    node->next=nullptr;
    node->op=op;
    node->fd=fd;
    node->argument=argument;
    node->mode=mode;
    if(actions->tail)actions->tail->next=node;
    else actions->head=node;
    actions->tail=node;
    return 0;
}
inline int launch(pid_t* child,const char* program,const char* search,
                  const posix_spawn_file_actions_t* actions,const posix_spawnattr_t* attributes,
                  char* const* args,char* const* environment) noexcept {
    if(attributes)return ENOSYS;
    if(!program||!args)return EINVAL;
    if(!*program)return ENOENT;
    const long pid=cx_linux_spawn(program,search,actions?actions->head:nullptr,args,environment);
    if(pid<0)return cx_errno_from_os(-pid);
    if(child)*child=static_cast<pid_t>(pid);
    return 0;
}
}
extern "C" {
inline int posix_spawn_file_actions_init(posix_spawn_file_actions_t* actions) noexcept {
    if(!actions)return EINVAL;
    actions->head=actions->tail=nullptr;
    return 0;
}
inline int posix_spawn_file_actions_destroy(posix_spawn_file_actions_t* actions) noexcept {
    if(!actions)return EINVAL;
    while(actions->head) {
        auto* item=actions->head;
        actions->head=item->next;
        std::free(item->path);
        std::free(item);
    }
    actions->tail=nullptr;
    return 0;
}
inline int posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t* actions,int from,int to) noexcept {
    if(from<0||to<0)return EBADF;
    return cx::native::spawn_detail::append(actions,cx::native::spawn_detail::operation::duplicate,from,to,0,nullptr);
}
inline int posix_spawn_file_actions_addclose(posix_spawn_file_actions_t* actions,int fd) noexcept {
    if(fd<0)return EBADF;
    return cx::native::spawn_detail::append(actions,cx::native::spawn_detail::operation::close_fd,fd,0,0,nullptr);
}
inline int posix_spawn_file_actions_addopen(posix_spawn_file_actions_t* actions,int fd,const char* path,
                                            int flags,mode_t mode) noexcept {
    if(fd<0)return EBADF;
    if(!path)return EINVAL;
    return cx::native::spawn_detail::append(actions,cx::native::spawn_detail::operation::open_fd,fd,flags,mode,path);
}
inline int posix_spawn_file_actions_addchdir_np(posix_spawn_file_actions_t* actions,const char* path) noexcept {
    if(!path)return EINVAL;
    return cx::native::spawn_detail::append(actions,cx::native::spawn_detail::operation::change_directory,0,0,0,path);
}
inline int posix_spawn(pid_t* child,const char* program,const posix_spawn_file_actions_t* actions,
                       const posix_spawnattr_t* attrs,char* const* args,char* const* environment) noexcept {
    return cx::native::spawn_detail::launch(child,program,nullptr,actions,attrs,args,environment);
}
inline int posix_spawnp(pid_t* child,const char* program,const posix_spawn_file_actions_t* actions,
                        const posix_spawnattr_t* attrs,char* const* args,char* const* environment) noexcept {
    const char* search=std::getenv("PATH");
    return cx::native::spawn_detail::launch(child,program,search?search:"/bin:/usr/bin",actions,attrs,args,environment);
}
}
