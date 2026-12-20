#include <memory>
constexpr void get(int** value) {*value=new int(9);}
constexpr void mod(int** value) {**value*=2;}
constexpr bool check() {
    std::unique_ptr<int> a;
    get(std::out_ptr(a));mod(std::inout_ptr(a));
    std::shared_ptr<int> b; get(std::out_ptr(b,std::default_delete<int>{}));
    int* c=nullptr; get(std::out_ptr(c));
    int n=*c;
    delete c;
    return *a==18 && *b==9 && n==9;
}
static_assert(check());
int main(){return !check();}
