// SPDX-License-Identifier: Apache-2.0
#include <cx/ipc/named_event.hpp>
#include <cx/ipc/named_mutex.hpp>
#include <cx/ipc/semaphore.hpp>
#include <cx/ipc/shared_memory.hpp>
#include <cx/app/environment.hpp>
#include <chrono>
#include <unistd.h>
#include <string>
using namespace cx::ipc;
using std::chrono::milliseconds;
int main() {
    const std::string prefix="cx-s40-"+std::to_string(getpid());
    const auto memory=prefix+"-map";
    {
        auto owner=SharedMemory::create(memory,4096);
        if(!owner || !owner->valid())return 1;
        auto view=SharedMemory::open(memory,4096,MappingAccess::read_only);
        if(!view || view->writable_bytes())return 2;
        auto bytes=owner->writable_bytes();
        if(!bytes)return 3;
        (*bytes)[1023]=std::byte{42};
        if(view->bytes()[1023]!=std::byte{42})return 4;
        auto duplicate=SharedMemory::create(memory,4096);
        if(duplicate || duplicate.error().code!=ErrorCode::already_exists)return 5;
    }
    if(SharedMemory::open(memory,4096,MappingAccess::read_only))return 6;
    auto sem=NamedSemaphore::create(prefix+"-sem",0,NamedSemaphore::platform_maximum());
    if(!sem)return 7;
    auto peer=NamedSemaphore::open(prefix+"-sem",NamedSemaphore::platform_maximum());
    if(!peer)return 8;
    auto wait=peer->wait_for(milliseconds(3));
    if(!wait || *wait || !sem->post())return 9;
    auto posted=peer->wait_for(milliseconds(20));
    if(!posted || !*posted)return 10;
    auto event=NamedEvent::create(prefix+"-event",EventReset::automatic);
    if(!event)return 11;
    auto listener=NamedEvent::open(prefix+"-event",EventReset::automatic);
    if(!listener)return 12;
    auto expired=listener->wait_for(milliseconds(2));
    if(!expired || *expired || !event->signal())return 13;
    auto hit=listener->wait_for(milliseconds(20));
    auto after=listener->wait_for(milliseconds(0));
    if(!hit || !*hit || !after || *after)return 14;
    auto mutex=NamedMutex::create(prefix+"-lock");
    if(!mutex)return 15;
    auto next=NamedMutex::open(prefix+"-lock");
    if(!next)return 16;
    auto locked=mutex->lock_for(milliseconds(20));
    if(!locked || *locked!=MutexAcquire::acquired)return 17;
    if(!mutex->unlock())return 18;
    auto second=next->lock_for(milliseconds(20));
    if(!second || *second!=MutexAcquire::acquired || !next->unlock())return 19;
    auto key=cx::TextView::check("CX_S40_LOCAL_ENV");
    auto value=cx::TextView::check("环境-value");
    if(!key || !value || !cx::app::set_env(*key,*value))return 20;
    auto actual=cx::app::env(*key);
    if(!actual || !*actual || (**actual).utf8()!=value->utf8())return 21;
    if(!cx::app::unset_env(*key))return 22;
    auto gone=cx::app::env(*key);
    if(!gone || *gone)return 23;
    return 42;
}
