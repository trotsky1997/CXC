// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/calendar_civil.hpp>
#include <cx/native_platform_linux.hpp>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// Linux x86-64. Calendar arithmetic is shared with the UTC source timestamp
// provider. Preserve its year bounds and never convert a broken zone to UTC.
struct tm {
    int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;
    long tm_gmtoff;
    const char* tm_zone;
};
static_assert(sizeof(tm)==56 && __builtin_offsetof(tm,tm_gmtoff)==40);
namespace cx::native::linux_calendar {
struct fields {int year,month,day,hour,minute,second,weekday,yearday;};
struct zone {
    int offset,dst;
    char name[256];
};
inline tm* convert(const fields& f,tm* out,long offset,int dst,const char* name) noexcept {
    *out=tm{f.second,f.minute,f.hour,f.day,f.month-1,f.year-1900,f.weekday,f.yearday,dst,offset,name};
    return out;
}
inline bool alpha(char c) noexcept {return ('a'<=c&&c<='z')||('A'<=c&&c<='Z');}
inline bool digit(char c) noexcept {return '0'<=c&&c<='9';}
inline bool abbreviation(const char*& p,zone& z) noexcept {
    const bool quoted=*p=='<';
    if(quoted)++p;
    unsigned n=0;
    while(alpha(*p)||(quoted&&(digit(*p)||*p=='+'||*p=='-'))) {
        if(n==255)return false;
        z.name[n++]=*p++;
    }
    z.name[n]=0;
    if(quoted && *p++!='>')return false;
    return n>=3;
}
inline bool number(const char*& p,int lo,int hi,int& n) noexcept {
    n=0;
    if(!digit(*p))return false;
    while(digit(*p)){
        n=n*10+(*p++-'0');
        if(n>hi)return false;
    }
    return n>=lo;
}
inline bool hours(const char*& p,int limit,int& seconds) noexcept {
    int sign=1,h=0,m=0,s=0;
    if(*p=='+'||*p=='-')sign=*p++=='-'?-1:1;
    if(!number(p,0,limit,h))return false;
    if(*p==':'){
        ++p;
        if(!number(p,0,59,m))return false;
        if(*p==':'){++p;if(!number(p,0,59,s))return false;}
    }
    seconds=sign*(h*3600+m*60+s);
    return true;
}
struct rule {
    char kind;
    int day,week,weekday,seconds;
};
inline bool parse_rule(const char*& p,rule& r) noexcept {
    if(*p++!=',')return false;
    r.kind=*p;
    if(*p=='M'){
        ++p;
        if(!number(p,1,12,r.day)||*p++!='.'||!number(p,1,5,r.week)||*p++!='.'||
           !number(p,0,6,r.weekday))return false;
    }else if(*p=='J'){
        ++p;if(!number(p,1,365,r.day))return false;
    }else if(!number(p,0,365,r.day))return false;
    r.seconds=7200;
    if(*p!='/')return true;
    ++p;
    return hours(p,167,r.seconds);
}
inline long transition(const rule& r,int year,int before) noexcept {
    using namespace cxc_native_calendar;
    long days=days_from_civil(year,1,1);
    if(r.kind=='M'){
        days=days_from_civil(year,r.day,1);
        const int first=static_cast<int>(((days+4)%7+7)%7);
        int delta=(r.weekday-first+7)%7+7*(r.week-1);
        if(delta>=month_length(year,r.day))delta-=7;
        days+=delta;
    } else if(r.kind=='J')days+=r.day-1+(r.day>=60&&leap(year)?1:0);
    else days+=r.day;
    return days*86400+r.seconds-before;
}
// POSIX offset signs are west of Greenwich. Evaluate adjacent civil years
// too, including southern seasons and signed transition hours outside a day.
inline bool posix(const char* p,time_t instant,int year,zone& out) noexcept {
    zone standard{},summer{};
    if(!abbreviation(p,standard))return false;
    if(!*p){
        if(!((standard.name[0]=='U'&&standard.name[1]=='T'&&standard.name[2]=='C')||
             (standard.name[0]=='G'&&standard.name[1]=='M'&&standard.name[2]=='T'))||standard.name[3])return false;
        out=standard;return true;
    }
    if(!hours(p,24,standard.offset))return false;
    standard.offset=-standard.offset;
    if(!*p){out=standard;return true;}
    if(!abbreviation(p,summer))return false;
    summer.dst=1;
    summer.offset=standard.offset+3600;
    if(*p!=','){
        if(!hours(p,24,summer.offset))return false;
        summer.offset=-summer.offset;
    }
    rule enter{},leave{};
    if(!parse_rule(p,enter)||!parse_rule(p,leave)||*p)return false;
    long latest=-9223372036854775807L;
    bool dst=false;
    for(int y=year-2;y<=year+1;++y){
        const long start=transition(enter,y,standard.offset);
        const long stop=transition(leave,y,summer.offset);
        if(start<=instant && start>latest){latest=start;dst=true;}
        if(stop<=instant && stop>latest){latest=stop;dst=false;}
    }
    out=dst?summer:standard;
    return true;
}
inline unsigned word(const unsigned char* p) noexcept {
    return (unsigned(p[0])<<24)|(unsigned(p[1])<<16)|(unsigned(p[2])<<8)|unsigned(p[3]);
}
inline long stamp(const unsigned char* p,unsigned width) noexcept {
    if(width==4)return static_cast<int>(word(p));
    return static_cast<long>((static_cast<unsigned long>(word(p))<<32)|word(p+4));
}
// Check both blocks before selecting the 64-bit transitions. Leap-adjusted
// files have a different time scale and are rejected on the POSIX clock.
inline bool tzif(const unsigned char* bytes,unsigned long left,time_t instant,int year,zone& out) noexcept {
    unsigned width=4;
    for(;;){
        if(left<44 || bytes[0]!='T'||bytes[1]!='Z'||bytes[2]!='i'||bytes[3]!='f')return false;
        const char version=bytes[4];
        if(version && version!='2' && version!='3' && version!='4')return false;
        if(!version && width==8)return false;
        const unsigned long universal=word(bytes+20),standard=word(bytes+24),leaps=word(bytes+28);
        const unsigned long count=word(bytes+32),types=word(bytes+36),chars=word(bytes+40);
        if(!types || types>256 || !chars || leaps || (universal&&universal!=types) ||
           (standard&&standard!=types))return false;
        const unsigned long length=44+count*(width+1)+types*6+chars+standard+universal;
        if(length>left)return false;
        if(version && width==4){
            bytes+=length;left-=length;width=8;
            continue;
        }
        const auto* times=bytes+44;
        const auto* indices=times+count*width;
        const auto* table=indices+count;
        const auto* names=table+types*6;
        if(names[chars-1])return false;
        unsigned active=0;
        for(unsigned i=0;i<types;++i){
            const auto* row=table+6*i;
            if(row[4]>1||row[5]>=chars)return false;
        }
        long previous=0;
        for(unsigned long i=0;i<count;++i) {
            const long at=stamp(times+width*i,width);
            if((i && at<=previous) || indices[i]>=types)return false;
            if(at<=instant)active=indices[i];
            previous=at;
        }
        if(version){
            const auto* tail=bytes+length;
            const auto n=left-length;
            if(n<2 || tail[0]!='\n' || tail[n-1]!='\n')return false;
            if(n>2 && (!count || instant>previous)){
                char text[1024];
                if(n-2>=sizeof(text))return false;
                for(unsigned i=0;i<n-2;++i){
                    if(!tail[1+i] || tail[1+i]=='\n')return false;
                    text[i]=static_cast<char>(tail[1+i]);
                }
                text[n-2]=0;
                return posix(text,instant,year,out);
            }
        }
        const auto* row=table+6*active;
        out.offset=static_cast<int>(word(row));
        out.dst=row[4];
        const auto* first=names+row[5];
        unsigned k=0;
        while(first[k]){
            if(k==255)return false;
            out.name[k]=static_cast<char>(first[k]);
            ++k;
        }
        out.name[k]=0;
        return true;
    }
}
inline bool load(int fd,time_t instant,int year,zone& out) noexcept {
    struct stat info{};
    if(::fstat(fd,&info)<0)return false;
    if(!S_ISREG(info.st_mode)||info.st_size<44||info.st_size>1048576){errno=EINVAL;return false;}
    const unsigned long size=info.st_size;
    auto* bytes=static_cast<unsigned char*>(std::malloc(size));
    if(!bytes){errno=ENOMEM;return false;}
    unsigned long at=0;
    while(at<size){
        const long n=::read(fd,bytes+at,size-at);
        if(n<0 && errno==EINTR)continue;
        if(n<=0){
            const int error=n<0?errno:EIO;
            std::free(bytes);errno=error;return false;
        }
        at+=static_cast<unsigned long>(n);
    }
    const bool valid=tzif(bytes,size,instant,year,out);
    std::free(bytes);
    if(!valid)errno=EINVAL;
    return valid;
}
inline bool select_zone(time_t instant,int year,zone& out) noexcept {
    const char* tz=std::getenv("TZ");
    if(tz && *tz==':')++tz;
    if(tz && !*tz)return posix("UTC0",instant,year,out);
    const char* file=tz?tz:"/etc/localtime";
    char path[4096];
    if(*file!='/'){
        const char* dir=std::getenv("TZDIR");
        if(!dir||!*dir)dir="/usr/share/zoneinfo";
        unsigned n=0;
        while(*dir){
            if(n>=sizeof(path)-2){errno=ENAMETOOLONG;return false;}
            path[n++]=*dir++;
        }
        path[n++]='/';
        while(*file){
            if(n>=sizeof(path)-1){errno=ENAMETOOLONG;return false;}
            path[n++]=*file++;
        }
        path[n]=0;file=path;
    }
    const int fd=::open(file,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0){
        if(errno!=ENOENT && errno!=ENOTDIR)return false;
        if(!tz)return posix("UTC0",instant,year,out);
        if(*tz=='/')return false;
        if(posix(tz,instant,year,out))return true;
        errno=EINVAL;return false;
    }
    bool ok=load(fd,instant,year,out);
    const int saved=errno;
    if(::close(fd)<0 && ok)return false;
    errno=saved;
    return ok;
}
}
extern "C" {
inline time_t time(time_t* result) noexcept {
    long long seconds=0;
    if(!cx::native::read_realtime_seconds(seconds)){errno=EIO;return -1;}
    if(result)*result=seconds;
    return seconds;
}
inline tm* gmtime_r(const time_t* instant,tm* out) noexcept {
    if(!instant||!out){errno=EINVAL;return nullptr;}
    cx::native::linux_calendar::fields fields{};
    if(!cxc_native_calendar::from_unix_fields(*instant,&fields)){errno=EOVERFLOW;return nullptr;}
    return cx::native::linux_calendar::convert(fields,out,0,0,"GMT");
}
inline tm* localtime_r(const time_t* instant,tm* out) noexcept {
    using namespace cx::native::linux_calendar;
    if(!instant||!out){errno=EINVAL;return nullptr;}
    fields utc{},local{};
    if(!cxc_native_calendar::from_unix_fields(*instant,&utc)){errno=EOVERFLOW;return nullptr;}
    const int saved=errno;
    zone z{};
    if(!select_zone(*instant,utc.year,z))return nullptr;
    // The year bound above leaves room for any signed 32-bit offset.
    if(!cxc_native_calendar::from_unix_fields(*instant+z.offset,&local)){errno=EOVERFLOW;return nullptr;}
    static thread_local char name[256];
    unsigned i=0;while(z.name[i]){name[i]=z.name[i];++i;}
    name[i]=0;
    errno=saved;
    return convert(local,out,z.offset,z.dst,name);
}
}
