#include <memory>
#pragma once
#include <list>
#include <forward_list>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <string>
struct Data {
    std::list<std::string> words;
    std::forward_list<int> order;
    std::map<int,std::string> labels;
    std::set<int> ids;
    std::unordered_map<int,int> counts;
    std::unordered_set<int> seen;
    std::shared_ptr<std::string> smart;
    std::weak_ptr<std::string> observer;
    std::shared_ptr<int[]> values;

};
Data make();
bool check(Data&);
