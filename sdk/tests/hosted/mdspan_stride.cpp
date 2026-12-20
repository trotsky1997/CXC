#include <mdspan>
#include <array>
int main(){
    int b[7]{};
    using X=std::extents<int,3>;
    std::layout_stride::mapping<X> m(X{}, std::array{2});
    std::mdspan<int,X,std::layout_stride> y(b,m);
    std::fill(y,5);
    return b[0]!=5 || b[1] || b[2]!=5 || b[4]!=5 || b[5];
}
