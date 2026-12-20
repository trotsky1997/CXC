#include "base.h"
int markers;
bool add_marker(int n){markers=10*markers+n;return true;}
struct D:B { int f(int n)override pre(add_marker(2)) post(r:r==8 && add_marker(3)) {return 2*n;} };
int main(){D d;return apply(d)!=8||markers!=1234;}
