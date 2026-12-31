// SPDX-License-Identifier: Apache-2.0
// Include C declarations before any C++ headers, as libyaml does.
#include <yaml.h>
#include <sqlite3.h>
#include <archive.h>
#include <archive_entry.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdarg.h>
#include <time.h>

static_assert(sizeof(va_list)==24 && alignof(va_list)==8);
int read_args(va_list args){
    if(va_arg(args,int)!=7 || va_arg(args,long)!=-19L)return 1;
    if(va_arg(args,double)!=2.25 || va_arg(args,int)!=8)return 2;
    if(va_arg(args,int)!=9 || va_arg(args,int)!=10 || va_arg(args,int)!=11)return 3;
    return 0;
}
int arguments(int count,...){
    va_list original,copy;
    va_start(original,count);
    va_copy(copy,original);
    const int first=read_args(original);
    const int second=read_args(copy);
    va_end(copy);
    va_end(original);
    return first?first:second;
}
int main(){
    if(arguments(7,7,-19L,2.25,8,9,10,11))return 1;
    // Include only ABI identities shared with external C declarations.
    // No caller-owned FILE or pthread object crosses a runtime boundary.
    const unsigned long values[]={
        sizeof(off_t),sizeof(ino_t),sizeof(mode_t),sizeof(ssize_t),sizeof(time_t),sizeof(struct tm),
        sizeof(struct stat),__builtin_offsetof(struct stat,st_mtim),sizeof(struct timeval),
        sizeof(suseconds_t),__builtin_offsetof(struct timeval,tv_usec),
        sizeof(va_list),alignof(va_list),sizeof(FILE*),
        sizeof(pthread_t),sizeof(pthread_key_t),sizeof(pthread_once_t),PTHREAD_ONCE_INIT,
        sizeof(CRYPTO_THREAD_ID),sizeof(CRYPTO_THREAD_LOCAL),sizeof(CRYPTO_ONCE),
        sizeof(OSSL_PARAM),__builtin_offsetof(OSSL_PARAM,return_size),
        sizeof(la_int64_t),sizeof(la_ssize_t),sizeof(sqlite3_int64),sizeof(sqlite3_io_methods),
        sizeof(yaml_parser_t),alignof(yaml_parser_t),__builtin_offsetof(yaml_parser_t,problem),
        sizeof(yaml_document_t),sizeof(yaml_event_t),sizeof(yaml_emitter_t),
    };
    const int fd=::open("layout.bin",O_CREAT|O_CLOEXEC|O_EXCL|O_WRONLY,0600);
    if(fd<0 || ::write(fd,values,sizeof(values))!=sizeof(values) || ::close(fd))return 2;
    return 42;
}
