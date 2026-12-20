#include <linalg>
#include <cmath>
namespace la=std::linalg;
int main(){
    using M=std::mdspan<double,std::extents<int,2,2>>;
    using V=std::mdspan<double,std::extents<int,2>>;
    double a[]={3,1,0,2},b[]={1,4},c[2]{},d[2]{};
    M A(a); V x(b), y(c), z(d);
    if(la::matrix_one_norm(A)!=3 ||la::matrix_inf_norm(A)!=4
       ||std::abs(la::matrix_frob_norm(A)-std::sqrt(14.))>1e-12) return 1;
    la::triangular_matrix_vector_product(A,la::upper_triangle,la::explicit_diagonal,x,y);
    if(y[0]!=7||y[1]!=8)return 2;
    la::triangular_matrix_vector_solve(A,la::upper_triangle,la::explicit_diagonal,y,z);
    if(z[0]!=1||z[1]!=4)return 3;
    la::symmetric_matrix_vector_product(A,la::upper_triangle,x,y);
    if (y[0]!=7||y[1]!=9)return 4;
    la::matrix_vector_product(A,x,y,z);
    if(z[0]!=14||z[1]!=17)return 5;
    la::matrix_rank_1_update(x,x,A);
    if(a[0]!=1||a[1]!=4||a[2]!=4||a[3]!=16)return 6;
    la::matrix_rank_1_update(x,x,A,A);
    if(a[0]!=2||a[1]!=8||a[2]!=8||a[3]!=32)return 7;
}
