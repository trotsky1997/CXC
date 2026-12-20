#include <linalg>
#include <complex>
#include <cmath>
namespace la=std::linalg;
using F=std::complex<double>;
using V=std::mdspan<F,std::extents<int,2>>;
using M=std::mdspan<F,std::extents<int,2,2>>;
int main(){
    F a[]={{1,2},{2,3}},b[]={{3,4},{1,1}},m[]={{2,0},{1,1},{0,0},{3,0}},z[2]{};
    V x(a), y(b), result(z); M A(m);
    if(la::dotc(x,y)!=std::conj(a[0])*b[0]+std::conj(a[1])*b[1])return 1;
    if(la::conjugate_transposed(A)[1,0]!=std::conj(m[1]))return 2;
    la::hermitian_matrix_vector_product(A,la::upper_triangle,x,result);
    if (z[0]!=m[0]*a[0]+m[1]*a[1] || z[1]!=std::conj(m[1])*a[0]+m[3]*a[1])return 3;
    auto [c,s,r]=la::setup_givens_rotation(a[0],b[0]);
    if(std::abs(c*c+std::norm(s)-1.)>1e-12 || std::abs(c*a[0]+s*b[0]-r)>1e-12)return 4;
}
