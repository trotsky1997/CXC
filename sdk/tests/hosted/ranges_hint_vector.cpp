#include <vector>
#include <ranges>
#include <memory>
#include <array>
struct Input {
 int *a,*b;
 unsigned hint;
 bool started=false;
 constexpr unsigned reserve_hint() const {if(started)throw 3;return hint;}
 struct I{
   using value_type=int;using difference_type=std::ptrdiff_t;
   int* p;int* last;
   constexpr int& operator*() const {return *p;}
   constexpr I& operator++(){++p;return *this;}
   constexpr void operator++(int){++*this;}
   friend constexpr bool operator==(I i,std::default_sentinel_t){return i.p==i.last;}
 };
 constexpr I begin(){if(started)throw 2;started=true;return {a,b};}
 constexpr auto end()const{return std::default_sentinel;}
};
static_assert(std::ranges::approximately_sized_range<Input>&&!std::ranges::forward_range<Input>);
constexpr bool test(){
 int data[]{1,2,3,4,5,6};
 std::vector<int> v(std::from_range,Input{data,data+6,7});
 if(v.size()!=6||v.capacity()<7||v.back()!=6)return false;
 v.assign_range(Input{data,data+3,3});
 int *p=v.data();v.append_range(Input{data,data+2,99});
 if(v.data()!=p||v.size()!=5||v[4]!=2)return false;
 auto low=Input{data,data+6,1};v.append_range(low);
 if(v.size()!=11||v[10]!=6)return false;
 v.shrink_to_fit();
 v.append_range(Input{v.data(),v.data()+5,2});
 if(v.size()!=16||v[11]!=1||v.back()!=2)return false;
 auto pos=v.insert_range(v.begin()+1,Input{data+3,data+6,3});
 if(*pos!=4||v[2]!=5||v[3]!=6||v[4]!=2||v.size()!=19)return false;
 std::vector<bool> b(std::from_range, Input{data,data+1,2});
 b.insert_range(b.begin(),Input{data,data+2,180});
 b.append_range(Input{data,data+4,150});
 if(b.size()!=7||!b.back())return false;
 auto more=Input{data,data+6,8}|std::views::chunk(2);
 auto first=more.begin();
 return std::ranges::reserve_hint(*first)==2;
}
static_assert(test());
template<class T> struct A{
 using value_type=T;
 int* n;
 T* allocate(std::size_t c){++*n;return std::allocator<T>{}.allocate(c);}
 void deallocate(T* p,std::size_t c){std::allocator<T>{}.deallocate(p,c);}
 bool operator==(const A&) const=default;
};
int main(){
 int data[64]{},calls=0;
 auto v=std::ranges::to<std::vector<int,A<int>>>(Input{data,data+64,64},A<int>{&calls});
 if(calls!=1||v.size()!=64)return 1;
 v.append_range(Input{data,data+64,64});
 if(calls!=2||v.size()!=128)return 2;
 v.insert_range(v.begin()+6,Input{data,data+64,64});
 if(calls!=3||v.size()!=192)return 3;
 return !test();
}
