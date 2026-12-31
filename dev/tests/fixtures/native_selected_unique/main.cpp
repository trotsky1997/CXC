// SPDX-License-Identifier: Apache-2.0
#include <memory>

struct Limit { int code; };
struct Ledger {
    int raw_allocations;
    int raw_releases;
    int attempts;
    int made;
    int destroyed;
    int live;
};
struct Item {
    Ledger* ledger;
    int value;
    Item(Ledger* counts,int n) : ledger(counts),value(n) {
        ++ledger->attempts;
        if(n<0) throw Limit{n};
        ++ledger->made;
        ++ledger->live;
    }
    ~Item() noexcept { ++ledger->destroyed;--ledger->live; }
};
struct Addressed {
    int value;
    Addressed* operator&() noexcept { return nullptr; }
};

int main() {
    Ledger counts{0,0,0,0,0,0};
    using Alloc=std::allocator<Item>;
    using Traits=std::allocator_traits<Alloc>;
    Alloc alloc;
    // The actual vendor create<T> pattern: real captured local allocator,
    // deallocation only until the actual lifetime begins, no extra destructor.
    // Like the real vendor lambda, no noexcept spelling; actual body uses
    // the selected nonthrowing deallocation operation.
    auto deleter=[&](Item* raw) {
        Traits::deallocate(alloc,raw,1);
        ++counts.raw_releases;
    };
    using Guard=std::unique_ptr<Item,decltype(deleter)>;
    bool caught=false;
    try {
        Item* raw=Traits::allocate(alloc,1);++counts.raw_allocations;
        Guard guard(raw,deleter);
        Traits::construct(alloc,guard.get(),&counts,-7);
        guard.release();
        return 1;
    } catch (const Limit& reason) { caught=reason.code==-7; }
    if(!caught || counts.raw_allocations!=1 || counts.raw_releases!=1 ||
       counts.attempts!=1 || counts.made!=0 || counts.destroyed!=0 || counts.live!=0) return 2;

    Item* published=nullptr;
    {
        Item* raw=Traits::allocate(alloc,1);++counts.raw_allocations;
        Guard guard(raw,deleter);
        if(guard==nullptr || nullptr==guard || !guard) return 3;
        Traits::construct(alloc,guard.get(),&counts,17);
        if(guard->value!=17 || counts.live!=1) return 4;
        published=guard.release();
        if(guard || guard.get()!=nullptr || counts.raw_releases!=1) return 5;
    }
    // Successful release transfers raw storage and live object; guard is
    // vacant, and only the recipient destroys/deallocates.
    if(!published || published->value!=17 || counts.destroyed!=0 || counts.live!=1) return 6;
    Traits::destroy(alloc,published);
    Traits::deallocate(alloc,published,1);++counts.raw_releases;
    if(counts.raw_allocations!=2 || counts.raw_releases!=2 ||
        counts.made!=1 || counts.destroyed!=1 || counts.live!=0) return 7;

    {
        Item* raw=Traits::allocate(alloc,1);++counts.raw_allocations;
        Guard first(raw,deleter);
        Guard moved(cx::rt::move(first));
        if(first!=nullptr || moved.get()!=raw || counts.raw_releases!=2) return 8;
        // Raw storage only, exactly one actual disposal, no destructor.
        moved.reset(); moved.reset(); moved=nullptr;
        if(moved || counts.raw_releases!=3 || counts.destroyed!=1) return 9;
    }
    if(counts.raw_allocations!=3 || counts.raw_releases!=3 || counts.live!=0) return 10;

    // Actual default_delete and make_unique use the selected allocation ABI.
    std::unique_ptr<Item> empty;
    std::unique_ptr<Item> null(nullptr);
    if(empty || null!=nullptr || nullptr!=null) return 11;
    {
        auto first=std::make_unique<Item>(&counts,23);
        std::unique_ptr<Item> moved(cx::rt::move(first));
        if(first || !moved || (*moved).value!=23 || counts.live!=1) return 12;
        moved.reset(moved.get()); // selected fail-safe self-reset
        if(!moved || counts.live!=1 || counts.destroyed!=1) return 13;
        Item* raw=moved.release();
        if(moved || !raw || counts.live!=1) return 14;
        delete raw;
    }
    if(counts.made!=2 || counts.destroyed!=2 || counts.live!=0) return 15;
    caught=false;
    try { auto impossible=std::make_unique<Item>(&counts,-9);return 16; }
    catch (const Limit& reason) { caught=reason.code==-9; }
    if(!caught || counts.attempts!=4 || counts.made!=2 || counts.destroyed!=2 || counts.live!=0) return 17;
    {
        std::unique_ptr<Item> direct(new Item(&counts,42));
        if(direct->value!=42) return 18;
        direct=nullptr;
        if(direct || counts.destroyed!=3 || counts.live!=0) return 19;
    }
    if(counts.attempts!=5 || counts.made!=3 || counts.destroyed!=3 || counts.live!=0) return 20;
    Addressed object{42};
    Addressed* raw=std::addressof(object);
    if(&object!=nullptr || !raw || raw->value!=42 ||
       std::pointer_traits<Addressed*>::pointer_to(object)!=raw || std::to_address(raw)!=raw) return 21;
    return 42;
}
