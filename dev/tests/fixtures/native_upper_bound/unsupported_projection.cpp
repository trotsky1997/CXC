#include <algorithm>
int main(){
    int a[]={1,2};
    return std::upper_bound(a,a+2,1,[](int x,int y){return x<y;},[](int x){return x;})==a;
}
