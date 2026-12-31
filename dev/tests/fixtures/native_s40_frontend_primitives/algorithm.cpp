// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <utility>
struct Cursor {
    int* p;
    int& operator*() const {return *p;}
    Cursor& operator++(){++p;return *this;}
    bool operator==(Cursor other) const {return p==other.p;}
    bool operator!=(Cursor other) const {return p!=other.p;}
};
struct MoveOnly {
    int value;
    MoveOnly(int n):value(n){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly& operator=(MoveOnly&& other) noexcept {
        if (this==&other) __builtin_trap();
        value=other.value;other.value=-1;
        return *this;
    }
};
int main() {
    int* empty=nullptr;
    auto none=std::minmax_element(empty,empty);
    if(none.first||none.second||std::max_element(empty,empty)||std::adjacent_find(empty,empty))return 1;
    if(std::remove_if(empty,empty,[](int){return true;})||std::min_element(empty,empty))return 2;
    int data[7]{};
    for(int n=1;n<=7;++n) {
        int cases=1;
        for(int i=0;i<n;++i)cases*=3;
        for(int code=0;code<cases;++code) {
            int left=0,right=0,firstMax=0,adjacent=n;
            int digits=code;
            for(int i=0;i<n;++i) {
                data[i]=digits%3;
                digits/=3;
                if(data[i]<data[left])left=i;
                if(data[i]>=data[right])right=i;
                if(data[i]>data[firstMax])firstMax=i;
                if(i && data[i-1]==data[i] && adjacent==n)adjacent=i-1;
            }
            int comparisons=0;
            auto bounds=std::minmax_element(Cursor{data},Cursor{data+n},
                [&](int a,int b){++comparisons;return a<b;});
            if(bounds.first.p!=data+left||bounds.second.p!=data+right)return 3;
            if(comparisons>3*(n-1)/2)return 4;
            if(std::max_element(data,data+n)!=data+firstMax||std::min_element(data,data+n)!=data+left)return 5;
            if(std::adjacent_find(data,data+n)!=data+adjacent)return 6;
        }
    }
    int sample[]={8,5,8,9};
    auto desc=std::minmax_element(sample,sample+4,[](int x,int y){return x>y;});
    if(desc.first!=sample+3||desc.second!=sample+1)return 7;
    auto pair=std::adjacent_find(sample,sample+4,[](int x,int y){return x+1==y;});
    if(pair!=sample+2)return 8;
    MoveOnly objects[]={1,2,4,3,5,6};
    int inspected=0;
    auto end=std::remove_if(objects,objects+6,[&](const MoveOnly& x){++inspected;return x.value%2==0;});
    if(inspected!=6||end!=objects+3||objects[0].value!=1||objects[1].value!=3||objects[2].value!=5)return 9;
    if(std::remove_if(objects,end,[](const MoveOnly&){return false;})!=end)return 10;
    if(std::remove_if(objects,end,[](const MoveOnly&){return true;})!=objects)return 11;
    if(std::min({7,3,9,4})!=3||std::max({7,3,9,4})!=9||std::min({2})!=2)return 12;
    struct Rank {int key; int id;};
    int comparisons=0;
    auto greater=[&](const Rank& a,const Rank& b){++comparisons;return a.key>b.key;};
    auto top=std::min({Rank{5,1},Rank{3,2},Rank{5,3}},greater);
    auto bottom=std::max({Rank{5,1},Rank{3,2},Rank{3,3}},greater);
    if(top.id!=1||bottom.id!=2||comparisons!=4)return 13;
    return 42;
}
