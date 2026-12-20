static_assert(sizeof(0uz)==sizeof(sizeof(int)));
static_assert(decltype(1Z)(-1)<0);
static_assert(0O7Z==7);
int main(){return 0;}
