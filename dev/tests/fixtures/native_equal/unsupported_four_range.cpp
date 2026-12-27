#include <algorithm>
int main() {
    const int a[]={1}, b[]={1};
    return std::equal(a,a+1,b,b+1)?0:1;
}
