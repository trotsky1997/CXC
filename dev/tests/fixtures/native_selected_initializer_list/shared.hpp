// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <initializer_list>

struct Counts {
    int attempts;
    int made;
    int copies;
    int live;
    int destroyed;
    int order;
};
struct Limit { int id; };
struct Tracked {
    Counts* counts;
    int id;
    Tracked(Counts* c,int n) : counts(c),id(n) {
        ++counts->attempts;
        if(n<0) throw Limit{n};
        ++counts->made;
        ++counts->live;
    }
    Tracked(const Tracked& other) noexcept : counts(other.counts),id(other.id) {
        ++counts->copies;
        ++counts->live;
    }
    ~Tracked() noexcept {
        ++counts->destroyed;
        --counts->live;
        counts->order=counts->order*10+id;
    }
};

int observe_ints(std::initializer_list<int> list);
int observe_items(std::initializer_list<Tracked> list);
