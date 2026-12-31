// SPDX-License-Identifier: Apache-2.0
#include <ctime>
#include <fcntl.h>
#include <cstdlib>
#include <cerrno>
#include <unistd.h>

namespace {
int output;
bool write_time(const std::tm& value) {
    int words[]={value.tm_sec,value.tm_min,value.tm_hour,value.tm_mday,value.tm_mon,
                 value.tm_year,value.tm_wday,value.tm_yday,value.tm_isdst,
                 static_cast<int>(value.tm_gmtoff)};
    return ::write(output,words,sizeof(words))==sizeof(words);
}

int run(char* zone) {
    char database[]="TZDIR=zones";
    char* env[]={zone,database,nullptr};
    auto saved=environ;
    environ=env;
#if __STDC_HOSTED__
    ::tzset();
#endif
    const std::time_t instants[]={
        -5364662400L,-2208988801L,-2208988800L,-2147483648L,-1,0,1,
        951782399,951782400,951868799,951868800,1609459199,1609459200,
        1710053999,1710054000,1730613599,1730613600,2147483647,2147483648L,
        4102444799L,4102444800L,7258118400L,13574563200L
    };
    std::tm local{},utc{};
    for(auto time:instants){
        if(::gmtime_r(&time,&utc)!=&utc || ::localtime_r(&time,&local)!=&local)return 11;
        if(!write_time(utc) || !write_time(local))return 12;
    }
    // Sample a complete leap season and a post-2038 century including
    // dates after the last stored TZif transition.
    for(int j=0;j<2;++j)for(int d=0;d<367;++d){
        const std::time_t time=(j?4102444800L:1704067200L)+86400L*d+12900;
        if(::localtime_r(&time,&local)!=&local || !write_time(local))return 13;
    }
    environ=saved;
    return 0;
}
}
int main(){
    std::time_t now=-1;
    const auto read=std::time(&now);
    if(read!=now || now<1600000000 || std::time(nullptr)<now)return 1;
    std::tm value{};
    const std::time_t past=-9223372036854775807L, future=9223372036854775807L;
    if(::gmtime_r(&future,&value)||errno!=EOVERFLOW||::gmtime_r(&past,&value)||errno!=EOVERFLOW)return 2;
    output=::open("calendar.bin",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(output<0)return 3;
    const char* zones[]={"TZ=UTC0","TZ=GMT-05:45","TZ=EST5EDT,M3.2.0/2,M11.1.0/2",
        "TZ=AEST-10AEDT-11,M10.1.0,M4.1.0/3","TZ=ABC-4DEF-5,J60/2,J303/2",
        "TZ=ABC0DEF,65/2,300/3","TZ=:America/New_York","TZ=Asia/Kathmandu",
        "TZ=Australia/Lord_Howe","TZ=Pacific/Apia","TZ=Europe/London","TZ=Africa/Casablanca"};
    for(auto zone:zones)if(int rc=run(const_cast<char*>(zone)))return rc;
#if !__STDC_HOSTED__
    // A rejected calendar must never look like a successful UTC cache day.
    const char* invalid[]={"TZ=bad-size","TZ=truncated","TZ=bad-index","TZ=bad-footer",
                          "TZ=not/installed","TZ=garbage","TZ=ABC1DEF,M13.1.2,M4.1.2","TZ=XYZ1DEF,367,364"};
    char database[]="TZDIR=zones";
    auto saved=environ;
    for(auto test:invalid){
        char* env[]={const_cast<char*>(test),database,nullptr};
        environ=env;
        value.tm_year=333;
        if(::localtime_r(&now,&value) || value.tm_year!=333 || errno!=EINVAL)return 14;
    }
    environ=saved;
#endif
    return ::close(output)==0?42:15;
}
