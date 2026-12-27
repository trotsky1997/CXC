struct Inner { int x; }; struct Flat { Inner a; int b; };
static_assert(__is_constructible(Flat,Inner,int));
