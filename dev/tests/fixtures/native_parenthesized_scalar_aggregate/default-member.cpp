struct Flat { int a; int b=5; };
static_assert(__is_constructible(Flat,int));
