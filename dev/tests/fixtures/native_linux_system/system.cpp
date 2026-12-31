// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>

struct Data {
    int* outer;
    pid_t tid;
    pthread_t parent;
    int rc;
};
void* operation(void* address) {
    auto* data=static_cast<Data*>(address);
    bool independent=&errno!=data->outer;
    if(!independent || gettid()==data->tid || pthread_equal(pthread_self(),data->parent))return nullptr;
    errno=EAGAIN;
    if(sched_yield()!=0 || errno!=EAGAIN)return nullptr;
    if(shm_open("/s40-not-here",O_RDONLY,0)!=-1 || errno!=ENOENT)return nullptr;
    data->rc=42;
    return address;
}
int main() {
    const unsigned long abi[]={
        sizeof(pthread_t),sizeof(pthread_attr_t),alignof(pthread_attr_t),
        sizeof(pthread_mutex_t),alignof(pthread_mutex_t),sizeof(pthread_cond_t),alignof(pthread_cond_t),
        sizeof(pthread_mutexattr_t),sizeof(pthread_condattr_t),sizeof(sem_t),alignof(sem_t),
        sizeof(timespec),sizeof(clockid_t),_SC_NPROCESSORS_ONLN,
        PTHREAD_PROCESS_SHARED,PTHREAD_MUTEX_ERRORCHECK,PTHREAD_MUTEX_ROBUST,
        EOWNERDEAD,ENOTRECOVERABLE,CLOCK_MONOTONIC,CLOCK_REALTIME
    };
    if(write(1,abi,sizeof(abi))!=sizeof(abi))return 1;
    if(sysconf(_SC_NPROCESSORS_ONLN)<=0 || sysconf(_SC_PAGESIZE)!=4096)return 2;
    timespec now{};
    if(clock_gettime(CLOCK_MONOTONIC,&now) || now.tv_sec<0 || now.tv_nsec<0 || now.tv_nsec>=1000000000)return 3;
    if(clock_gettime(-1,&now)!=-1 || errno!=EINVAL)return 4;
    pthread_attr_t attr{};
    if(pthread_attr_init(&attr) || pthread_attr_setstacksize(&attr,1<<20))return 5;
    Data data{&errno,gettid(),pthread_self(),0};
    pthread_t worker{};
    errno=EBUSY;
    if(pthread_create(&worker,&attr,operation,&data)!=0)return 6;
    if(pthread_attr_destroy(&attr)!=0)return 7;
    void* status=nullptr;
    if(pthread_join(worker,&status)!=0 || status!=&data || data.rc!=42 || errno!=EBUSY)return 8;
    const char* name="CX_S40_LOCAL_TEST";
    if(setenv(name,"first",1) || !std::getenv(name) || std::strcmp(std::getenv(name),"first"))return 9;
    if(setenv(name,"ignored",0) || std::strcmp(std::getenv(name),"first"))return 10;
    if(setenv(name,"second",1))return 11;
    bool present=false;
    for(char** it=environ;it&&*it;++it)if(!std::strcmp(*it,"CX_S40_LOCAL_TEST=second"))present=true;
    if(!present)return 12;
    char** before=environ;
    if(setenv("a=b","z",1)!=-1 || errno!=EINVAL || environ!=before)return 13;
    if(unsetenv(name) || std::getenv(name))return 14;
    for(char** it=environ;it&&*it;++it)if(!std::strncmp(*it,"CX_S40_LOCAL_TEST=",18))return 15;
    return 42;
}
