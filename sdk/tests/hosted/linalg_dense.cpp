#include <linalg>
#include <cassert>
static_assert(__cpp_lib_linalg>=202511L);
namespace la=std::linalg;
int main(){
    using mat=std::mdspan<double,std::extents<int,2,2>>;
    using vec=std::mdspan<double,std::extents<int,2>>;
    double a[]={1,2,3,4}, b[]={3,4}, c[4]{}, z[2]{};
    mat A(a), C(c);
    vec x(b), y(z);
    la::matrix_product(A,A,C);
    assert(c[0]==7 && c[1]==10 && c[2]==15 && c[3]==22);
    la::matrix_vector_product(A,x,y);
    assert(z[0]==11 && z[1]==25);
    assert(la::dot(x,x)==25);
    assert(la::vector_two_norm(x)==5);
    la::matrix_vector_product(la::transposed(A),x,y);
    assert(z[0]==15 && z[1]==22);
    la::matrix_product(std::execution::seq,la::scaled(2.,A),A,C);
    assert(c[0]==14 && c[3]==44);
}
