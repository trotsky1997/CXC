#pragma once
extern int markers;
bool add_marker(int);
struct B{virtual int f(int n) pre(n==4 && add_marker(1))post(r:r==8 && add_marker(4))=0;};
int apply(B&);
