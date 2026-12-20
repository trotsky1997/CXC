#include "containers.h"
Data make(){
    Data d{{"alpha","beta"}, {3,1}, {{1,"one"},{2,"two"}}, {1,2}, {{1,3}}, {7,8}};
    d.words.emplace_back("gamma");
    for(int n=10;n<100;++n){d.ids.insert(n);d.counts[n]=n;d.labels[n]=std::to_string(n);}
    d.smart=std::make_shared<std::string>("cx");
    d.observer=d.smart;
    d.values=std::make_shared<int[]>(4,7);
    return d;
}
bool check(Data& d){
    if(d.words.front()!="gamma"||d.order.front()!=1||d.labels.at(1)!="ONE")return false;
    if(d.ids.contains(2)||d.counts.at(1)!=8||d.seen.size()!=3)return false;
    if(!d.observer.expired() || *d.smart!="new" || d.values[2]!=8) return false;
    d.values.reset();
    auto node=d.labels.extract(1);node.key()=5;d.labels.insert(std::move(node));
    d.seen.erase(8);
    return true;
}
