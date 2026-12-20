#include <linalg>
#include <cmath>
#include <complex>
#include <limits>
namespace la=std::linalg;
int main() {
    double a[]={3,1,0,2};
    std::mdspan<double,std::extents<int,2,2>> m(a);
    std::mdspan<double,std::extents<int,4>> v(a);
    if (std::abs(la::matrix_frob_norm(m,2.)-std::sqrt(18.))>1e-12)return 1;
    for(double scale:{1e-245,1e230}) {
        a[0]=3*scale;a[1]=4*scale;a[2]=a[3]=0.;
        if (std::abs(la::matrix_frob_norm(m)/scale-5.)>1e-12)return 2;
        if (std::abs(la::vector_two_norm(v)/scale-5.)>1e-12)return 3;
    }
    using Z=std::complex<double>;
    Z z[]={{3,4},{0.,0.}};
    std::mdspan<Z,std::extents<int,1,2>> cm(z);
    auto r=la::matrix_frob_norm(cm,Z(0,12));
    if(std::abs(r-Z(13,0))>1e-12)return 4;
    std::mdspan<double,std::dextents<int,2>> empty(a,0,2);
    if (la::matrix_frob_norm(empty,-2.)!=2.) return 5;
    a[0]=a[1]=std::numeric_limits<double>::infinity();
    return !std::isinf(la::matrix_frob_norm(m));
}
