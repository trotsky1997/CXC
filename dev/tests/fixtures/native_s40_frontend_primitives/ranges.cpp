// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
struct Entry { int key; int serial; };
struct Less {bool operator()(const Entry& a,const Entry& b) const {return a.key<b.key;}};
struct Forward {
    int* p;
    int& operator*() const {return *p;}
    Forward& operator++(){++p;return *this;}
    bool operator==(Forward other) const {return p==other.p;}
    bool operator!=(Forward other) const {return p!=other.p;}
};
int main() {
    int* nil=nullptr;
    if(std::rotate(nil,nil,nil)||!std::is_sorted(nil,nil)||!std::includes(nil,nil,nil,nil))return 1;
    if(std::copy_n(nil,-3,nil)||std::copy_n(nil,0,nil)||std::merge(nil,nil,nil,nil,nil))return 2;
    std::stable_sort(nil,nil);
    if(std::stable_partition(nil,nil,[](int){return true;}))return 3;
    int numbers[40];
    for(int n=1;n<40;++n)for(int cut=0;cut<=n;++cut) {
        for(int i=0;i<n;++i)numbers[i]=i;
        Forward result=std::rotate(Forward{numbers},Forward{numbers+cut},Forward{numbers+n});
        if(result.p!=numbers+(n-cut))return 4;
        for(int i=0;i<n;++i)if(numbers[i]!=(cut+i)%n)return 5;
    }
    Entry records[97];
    for(int n=0;n<=97;++n) {
        for(int i=0;i<n;++i)records[i]={((i*7+3)%11),i};
        std::stable_sort(records,records+n,Less{});
        if(!std::is_sorted(records,records+n,Less{}))return 6;
        bool seen[97]{};
        for(int i=0;i<n;++i) {
            int serial=records[i].serial;
            if(serial<0||serial>=n||seen[serial]||records[i].key!=(serial*7+3)%11)return 7;
            seen[serial]=true;
            if(i&&records[i].key==records[i-1].key&&records[i].serial<records[i-1].serial)return 8;
        }
        for(int i=0;i<n;++i)records[i]={i%3,i};
        int calls=0;
        Entry* split=std::stable_partition(records,records+n,[&](const Entry& e){++calls;return e.key==0;});
        if(calls!=n||split!=records+(n+2)/3)return 9;
        int at=0;
        for(int phase=0;phase<2;++phase)for(int i=0;i<n;++i)
            if((i%3==0)==(phase==0)&&records[at++].serial!=i)return 10;
    }
    Entry a[]={{1,0},{2,1},{2,2},{4,3}},b[]={{2,4},{3,5}},out[6];
    if(std::merge(a,a+4,b,b+2,out,Less{})!=out+6)return 11;
    int order[]={0,1,2,4,5,3};
    for(int i=0;i<6;++i)if(out[i].serial!=order[i])return 12;
    int left[]={1,1,2,3,4},right[]={1,1,2},extra[]={1,1,1};
    if(!std::includes(left,left+5,right,right+3)||std::includes(left,left+5,extra,extra+3))return 13;
    if(!std::includes(left,left+5,nil,nil)||std::includes(nil,nil,right,right+1))return 14;
    if(std::copy_n(left,5,numbers)!=numbers+5||!std::equal(left,left+5,numbers))return 15;
    if(std::is_sorted(order,order+6))return 16;
    std::stable_sort(order,order+6);
    for(int i=0;i<6;++i)if(order[i]!=i)return 17;
    auto first=std::equal_range(left,left+5,1);
    if(first.first!=left||first.second!=left+2)return 18;
    auto empty=std::equal_range(nil,nil,0);
    if(empty.first||empty.second)return 19;
    int descending[]={9,7,7,4};
    auto missing=std::equal_range(Forward{descending},Forward{descending+4},6,[](int a,int b){return a>b;});
    if(missing.first.p!=descending+3||missing.second.p!=descending+3)return 20;
    std::replace(Forward{descending},Forward{descending+4},7,8);
    if(descending[0]!=9||descending[1]!=8||descending[2]!=8||descending[3]!=4)return 21;
    std::replace(nil,nil,1,2);
    return 42;
}
