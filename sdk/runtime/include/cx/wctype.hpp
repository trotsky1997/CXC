// SPDX-License-Identifier: Apache-2.0
#pragma once

#if defined(__WINT_TYPE__)
typedef __WINT_TYPE__ wint_t;
#elif defined(_WIN32)
typedef unsigned short wint_t;
#else
typedef unsigned int wint_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WEOF
#define WEOF ((wint_t)-1)
#endif

#if defined(_WIN32)
typedef unsigned short wctype_t;
typedef unsigned short wctrans_t;
#else
typedef unsigned long wctype_t;
typedef unsigned long wctrans_t;
#endif

int iswalnum(wint_t);
int iswalpha(wint_t);
int iswblank(wint_t);
int iswcntrl(wint_t);
int iswdigit(wint_t);
int iswgraph(wint_t);
int iswlower(wint_t);
int iswprint(wint_t);
int iswpunct(wint_t);
int iswspace(wint_t);
int iswupper(wint_t);
int iswxdigit(wint_t);
wint_t towlower(wint_t);
wint_t towupper(wint_t);
wctype_t wctype(const char*);
int iswctype(wint_t, wctype_t);
wctrans_t wctrans(const char*);
wint_t towctrans(wint_t, wctrans_t);

#ifdef __cplusplus
}

namespace std {
using ::wint_t; using ::wctype_t; using ::wctrans_t;
using ::iswalnum; using ::iswalpha; using ::iswblank; using ::iswcntrl;
using ::iswdigit; using ::iswgraph; using ::iswlower; using ::iswprint;
using ::iswpunct; using ::iswspace; using ::iswupper; using ::iswxdigit;
using ::towlower; using ::towupper; using ::wctype; using ::iswctype;
using ::wctrans; using ::towctrans;
}
#endif
