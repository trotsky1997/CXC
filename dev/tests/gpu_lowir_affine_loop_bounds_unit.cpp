#include "gpu_compile/lowir_affine_loop_bounds.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    auto less=AffineBoundRelation::less;
    auto greater=AffineBoundRelation::greater;
    auto increasing=affine_trip_count(0,10,3,32,false,less);
    assert(increasing&&increasing->continuing_headers==4&&increasing->terminal_value==12);
    auto decreasing=affine_trip_count(8,1,-2,32,false,greater);
    assert(decreasing&&decreasing->continuing_headers==4&&decreasing->terminal_value==0);
    auto signed_loop=affine_trip_count(254,4,2,8,true,less);
    assert(signed_loop&&signed_loop->continuing_headers==3&&signed_loop->terminal_value==4);
    assert(!affine_trip_count(250,255,2,8,false,less));
    assert(!affine_trip_count(1,10,-1,8,false,less));
    assert(affine_trip_count(5,5,1,8,false,less)->continuing_headers==0);
}
