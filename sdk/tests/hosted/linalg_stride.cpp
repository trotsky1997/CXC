#include <linalg>
#include <array>
namespace la=std::linalg;
int main(){
    double a[]={1,2,3,-1,4,5,6,-2},b[]={2,3,4},y[2]{};
    using E=std::dextents<int,2>;
    std::layout_stride::mapping<E> strides(E(2,3), std::array<int,2>{4,1});
    std::mdspan<double,E,std::layout_stride> A(a,strides);
    std::mdspan<double,std::dextents<int,1>> x(b,3), out(y,2);
    la::matrix_vector_product(A,x,out);
    if(y[0]!=20||y[1]!=47)return 1;
    std::mdspan<double,std::dextents<int,1>> empty(a,0);
    return la::dot(empty,empty,7.)!=7;
}
