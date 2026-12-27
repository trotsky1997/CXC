struct Flat { int a; double b; };
static_assert(!__is_constructible(Flat,int,double));
int main(){return 42;}
