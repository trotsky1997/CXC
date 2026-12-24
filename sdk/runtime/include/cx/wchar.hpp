// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/wchar.hpp is the freestanding wide API"
#endif
#include "mbstate.hpp"
#include "wctype.hpp"
#include "stdio.hpp"
extern "C" {
__SIZE_TYPE__ wcslen(const wchar_t*);
wchar_t* wcscpy(wchar_t*,const wchar_t*);
wchar_t* wcsncpy(wchar_t*,const wchar_t*,__SIZE_TYPE__);
wchar_t* wcscat(wchar_t*,const wchar_t*);
wchar_t* wcsncat(wchar_t*,const wchar_t*,__SIZE_TYPE__);
int wcscmp(const wchar_t*,const wchar_t*);
int wcsncmp(const wchar_t*,const wchar_t*,__SIZE_TYPE__);
__SIZE_TYPE__ wcsspn(const wchar_t*,const wchar_t*);
__SIZE_TYPE__ wcscspn(const wchar_t*,const wchar_t*);
wchar_t* wcspbrk(const wchar_t*,const wchar_t*);
wchar_t* wcschr(const wchar_t*,wchar_t);
wchar_t* wcsrchr(const wchar_t*,wchar_t);
wchar_t* wcsstr(const wchar_t*,const wchar_t*);
wchar_t* wcstok(wchar_t*,const wchar_t*,wchar_t**);
wchar_t* wmemcpy(wchar_t*,const wchar_t*,__SIZE_TYPE__);
wchar_t* wmemmove(wchar_t*,const wchar_t*,__SIZE_TYPE__);
wchar_t* wmemset(wchar_t*,wchar_t,__SIZE_TYPE__);
int wmemcmp(const wchar_t*,const wchar_t*,__SIZE_TYPE__);
wchar_t* wmemchr(const wchar_t*,wchar_t,__SIZE_TYPE__);
int wcscoll(const wchar_t*,const wchar_t*);
__SIZE_TYPE__ wcsxfrm(wchar_t*,const wchar_t*,__SIZE_TYPE__);
int mbsinit(const mbstate_t*) noexcept;
__SIZE_TYPE__ mbrtowc(wchar_t*,const char*,__SIZE_TYPE__,mbstate_t*) noexcept;
__SIZE_TYPE__ mbrlen(const char*,__SIZE_TYPE__,mbstate_t*) noexcept;
__SIZE_TYPE__ wcrtomb(char*,wchar_t,mbstate_t*) noexcept;
__SIZE_TYPE__ mbsrtowcs(wchar_t*,const char**,__SIZE_TYPE__,mbstate_t*) noexcept;
__SIZE_TYPE__ wcsrtombs(char*,const wchar_t**,__SIZE_TYPE__,mbstate_t*) noexcept;
wint_t btowc(int) noexcept;
int wctob(wint_t) noexcept;
int fwide(FILE*,int) noexcept;
wint_t fgetwc(FILE*);
wint_t getwc(FILE*);
wint_t getwchar();
wint_t fputwc(wchar_t,FILE*);
wint_t putwc(wchar_t,FILE*);
wint_t putwchar(wchar_t);
wint_t ungetwc(wint_t,FILE*);
wchar_t* fgetws(wchar_t*,int,FILE*);
int fputws(const wchar_t*,FILE*);
}
namespace std {
using ::wcslen,::wcscpy,::wcsncpy,::wcscat,::wcsncat,::wcscmp,::wcsncmp;
using ::wcsspn,::wcscspn,::wcstok,::wmemcpy,::wmemmove,::wmemset,::wmemcmp;
using ::wcscoll,::wcsxfrm;
using ::mbsinit,::mbrtowc,::mbrlen,::wcrtomb,::mbsrtowcs,::wcsrtombs,::btowc,::wctob;
using ::fwide,::fgetwc,::getwc,::getwchar,::fputwc,::putwc,::putwchar,::ungetwc,::fgetws,::fputws;
inline const wchar_t* wcschr(const wchar_t* p,wchar_t c){return ::wcschr(p,c);}
inline wchar_t* wcschr(wchar_t* p,wchar_t c){return ::wcschr(p,c);}
inline const wchar_t* wcsrchr(const wchar_t* p,wchar_t c){return ::wcsrchr(p,c);}
inline wchar_t* wcsrchr(wchar_t* p,wchar_t c){return ::wcsrchr(p,c);}
inline const wchar_t* wcspbrk(const wchar_t* p,const wchar_t* s){return ::wcspbrk(p,s);}
inline wchar_t* wcspbrk(wchar_t* p,const wchar_t* s){return ::wcspbrk(p,s);}
inline const wchar_t* wcsstr(const wchar_t* p,const wchar_t* s){return ::wcsstr(p,s);}
inline wchar_t* wcsstr(wchar_t* p,const wchar_t* s){return ::wcsstr(p,s);}
inline const wchar_t* wmemchr(const wchar_t* p,wchar_t c,__SIZE_TYPE__ n){return ::wmemchr(p,c,n);}
inline wchar_t* wmemchr(wchar_t* p,wchar_t c,__SIZE_TYPE__ n){return ::wmemchr(p,c,n);}
}
