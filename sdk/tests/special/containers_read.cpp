#include "containers.h"
int main(){
    auto d=make();
    d.words.reverse();d.order.sort();d.labels.at(1)="ONE";d.counts.at(1)+=5;
    d.ids.erase(2);d.seen.insert(9);
    if(*d.observer.lock()!="cx" || d.values[1]!=7)return 2;
    d.smart=std::make_shared<std::string>("new");
    d.values[2]++;
    if(!check(d))return 1;
    return d.labels.at(5)!="ONE"||d.labels.at(87)!="87"||d.seen.contains(8);
}
