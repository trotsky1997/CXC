#include <linalg>
#include <cmath>
namespace la=std::linalg;
int main(){
    using V=std::mdspan<double,std::extents<int,3>>;
    double a[]={-1,3,-2},b[]={1,2,3},c[3]{};
    V x(a),y(b),z(c);
    if (la::vector_abs_sum(x)!=6 || la::vector_abs_sum(x,1.)!=7
        || la::vector_idx_abs_max(x)!=1 || la::dot(x,y)!=-1 || la::dot(x,y,5.)!=4) return 1;
    la::add(x,y,z);
    if(c[0]!=0||c[1]!=5||c[2]!=1)return 2;
    la::scale(2.,z);
    la::copy(z,y);
    if (b[1]!=10 || b[2]!=2)return 3;
    la::swap_elements(y,x);
    if (a[0]!=0|| b[0]!=-1||a[1]!=10)return 4;
    auto [cs,sn,r]=la::setup_givens_rotation(3.,4.);
    if(std::abs(cs-0.6)>1e-13||std::abs(sn-0.8)>1e-13||std::abs(r-5.)>1e-13)return 5;
    a[0]=3.;b[0]=4.;
    la::apply_givens_rotation(x,y,cs,sn);
    if(std::abs(x[0]-5.)>1e-13 || std::abs(y[0])>1e-13)return 6;
}
