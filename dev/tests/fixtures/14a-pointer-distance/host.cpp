// SPDX-License-Identifier: Apache-2.0
extern "C" long long same_base(int*,int,int);
extern "C" long long fixed_distance(int*,int);
extern "C" long long wide_distance(long long*,int,int);
extern "C" long long distinct_base(int*,int*,long long,long long);
extern "C" long long full_width_distance(int*,long long,long long);
int main() {
    int array[16]={};
    long long wide[16]={};
    struct Case { long long i,j,want32,want64; };
    // Base is element 4; every intermediate pointer is in the array
    // or exactly one past its end.
    const Case cases[]={{0,0,2,-2},{2,5,-1,-5},{5,2,5,1},{-3,-2,1,-3},
                        {-4,0,-2,-6},{9,8,3,-1},{0,8,-6,-10}};
    for(auto c:cases)
        if(same_base(array+4,c.i,c.j)!=c.want32 ||
           wide_distance(wide+4,c.i,c.j)!=c.want64 ||
           full_width_distance(array+4,c.i,c.j)!=c.want32)return 1;
    const long long fixed[]={-3,0,4,9};
    for(auto i:fixed) if(fixed_distance(array+4,i)!=4)return 2;
    if(distinct_base(array+4,array+7,2,1)!=-2)return 3;
    if(distinct_base(array+7,array+4,-1,2)!=0)return 4;
    if(distinct_base(array,array+4,16,0)!=12)return 5;
}
