#pragma once

#ifndef EOF
#define EOF (-1)
#endif

#ifdef __cplusplus
extern "C" {
#endif
int isalnum(int);
int isalpha(int);
int isblank(int);
int iscntrl(int);
int isdigit(int);
int isgraph(int);
int islower(int);
int isprint(int);
int ispunct(int);
int isspace(int);
int isupper(int);
int isxdigit(int);
int tolower(int);
int toupper(int);
#ifdef __cplusplus
}

namespace std {
using ::isalnum; using ::isalpha; using ::isblank; using ::iscntrl;
using ::isdigit; using ::isgraph; using ::islower; using ::isprint;
using ::ispunct; using ::isspace; using ::isupper; using ::isxdigit;
using ::tolower; using ::toupper;
}
#endif
