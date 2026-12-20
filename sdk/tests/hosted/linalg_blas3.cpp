#include <linalg>
#include <cmath>
namespace la=std::linalg;
int main(){
    using M=std::mdspan<double,std::extents<int,2,2>>;
    double a[]={3,1,0,2},b[]={1,4,1,2},c[4]{},d[4]{};
    M A(a),B(b),C(c),D(d);
    la::triangular_matrix_product(A,la::upper_triangle,la::explicit_diagonal,B,C);
    if(c[0]!=4||c[1]!=14||c[2]!=2||c[3]!=4)return 1;
    la::triangular_matrix_matrix_left_solve(A,la::upper_triangle,la::explicit_diagonal,C,D);
    for(int i=0;i<4;++i)if(b[i]!=d[i])return 2;
    la::triangular_matrix_product(B,A,la::upper_triangle,la::explicit_diagonal,C);
    la::triangular_matrix_matrix_right_solve(A,la::upper_triangle,la::explicit_diagonal,C,D);
    for(int i=0;i<4;++i)if(b[i]!=d[i])return 3;
    la::symmetric_matrix_product(A,la::upper_triangle,B,C);
    if(c[0]!=4||c[1]!=14||c[2]!=3||c[3]!=8)return 4;
    la::symmetric_matrix_rank_k_update(1.,B,D,la::upper_triangle);
    if(d[0]!=17||d[1]!=9||d[3]!=5)return 5;
    la::symmetric_matrix_rank_k_update(1.,B,B,D,la::upper_triangle);
    if(d[0]!=18||d[1]!=13||d[3]!=7)return 6;
}
