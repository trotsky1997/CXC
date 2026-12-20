#include <memory>
constexpr bool arrays(){
 auto r=std::make_shared<int[]>(3,6);
 auto v=std::make_shared<long[4]>();
 auto p=std::make_shared_for_overwrite<int[]>(2);
 p[1]=45;
 auto w=std::allocate_shared<int[]>(std::allocator<int>{},3,7);
 auto t=std::make_shared<int[][2]>(3,{1,4});
 return t[1][1]==4 && r[2]==6 && v[1]==0 && p[1]==45 && w[0]==7;
}
static_assert(arrays());
int main(){return !arrays();}
