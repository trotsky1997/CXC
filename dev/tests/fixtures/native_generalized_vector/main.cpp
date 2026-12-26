// SPDX-License-Identifier: Apache-2.0
#include "../../../cxc_interpret_input_plan_types.h"
#include "../../../src/driver/native_module_bmi.h"
#include <stdexcept>
#include <cx/utility_core.hpp>

using cxc::interpretation::InputLowering;
using cxc::interpretation::InputPlan;

struct Life {
    int alive=0, copies=0, attempts=0, moves=0, destroyed=0;
};
struct Tracked {
    Life* life;
    int value;
    int fail;
    Tracked(Life& log,int v,int f=0) noexcept : life(&log),value(v),fail(f) {++life->alive;}
    Tracked(const Tracked& source) : life(source.life),value(source.value),fail(source.fail) {
        ++life->attempts;
        if(fail==1)throw 71;
        if(fail==2)throw std::bad_alloc();
        ++life->copies;++life->alive;
    }
    Tracked(Tracked&& source) noexcept : life(source.life),value(source.value),fail(source.fail) {
        ++life->moves;++life->alive;
    }
    Tracked& operator=(const Tracked&)=delete;
    Tracked& operator=(Tracked&&)=delete;
    ~Tracked() noexcept {--life->alive;++life->destroyed;}
};
bool default_fail=false;
int default_alive=0;
struct DefaultBomb {
    int value=42;
    DefaultBomb(){if(default_fail)throw 23;++default_alive;}
    DefaultBomb(const DefaultBomb&)=delete;
    DefaultBomb(DefaultBomb&& source) noexcept : value(source.value){++default_alive;}
    ~DefaultBomb() noexcept {--default_alive;}
};

int main(){
    // Actual original production type, not a stand-in. Preserve all
    // nested owned strings and argument vectors through copy/relocation.
    InputLowering file;
    file.source="unit.cpp";file.lowir="program.lowir";
    file.argv.push_back("--emit-lowir");file.argv.push_back("unit.cpp");
    InputPlan plan;
    plan.language="c++";plan.files.push_back(file);
    if(!plan.supported()||plan.files.size()!=1||
       plan.files[0].source!="unit.cpp"||plan.files[0].argv.size()!=2||
       plan.files[0].argv[1]!="unit.cpp")return 1;
    if(plan.files[0].source.data()==file.source.data()||
       plan.files[0].argv[1].data()==file.argv[1].data())return 2;
    InputPlan copied(plan);
    file.source="input.cpp";plan.files[0].argv[1]="changed";
    if(copied.files[0].source!="unit.cpp"||copied.files[0].argv[1]!="unit.cpp")return 3;
    const auto* owned=copied.files[0].source.data();
    copied.files.reserve(8);
    if(copied.files[0].source.data()!=owned||copied.files.size()!=1)return 4;
    copied.files.push_back(copied.files[0]);
    if(copied.files.size()!=2||copied.files[1].source!="unit.cpp"||
       copied.files[1].source.data()==copied.files[0].source.data())return 5;
    // Real next module BMI production element with nested strings/bytes.
    driver::NativeModuleBmiRecord record;
    record.name="export";record.symbol="symbol";record.file="unit.cpp";
    record.parameters.push_back(17);
    driver::NativeModuleBmi bmi;
    bmi.exports.push_back(record);
    auto clone=bmi;
    record.name="changed";
    if(clone.exports[0].name!="export"||clone.exports[0].parameters[0]!=17||
       clone.exports[0].name.data()==bmi.exports[0].name.data())return 6;

    Life life;
    {
        std::vector<Tracked> v;
        v.reserve(2);
        Tracked a(life,1),b(life,2,1);
        v.push_back(a);v.push_back(cx::rt::move(b));
        auto* before=v.data();auto cap=v.capacity();auto living=life.alive;
        bool caught=false;
        // Full growth from aliased source: real copy throw before any
        // old relocation, with original identity/capacity unchanged.
        try {v.push_back(v[1]);} catch(int code){caught=code==71;}
        if(!caught||v.data()!=before||v.capacity()!=cap||v.size()!=2||
           v[1].value!=2||life.alive!=living)return 7;
        v.reserve(8);before=v.data();cap=v.capacity();
        Tracked extras[2]={{life,3,0},{life,4,1}};
        living=life.alive;const auto destroyed=life.destroyed;
        caught=false;
        // No-growth append creates first suffix then throws on second;
        // old prefix untouched, exactly one completed suffix destroyed.
        try {v.insert(v.end(),extras,extras+2);} catch(int code){caught=code==71;}
        if(!caught||v.data()!=before||v.capacity()!=cap||v.size()!=2||
           v[0].value!=1||life.alive!=living||life.destroyed!=destroyed+1)return 8;
        std::vector<Tracked> destination;
        destination.push_back(a);
        auto* old=destination.data();auto old_cap=destination.capacity();
        living=life.alive;caught=false;
        try {destination=v;} catch(int code){caught=code==71;}
        if(!caught||destination.data()!=old||destination.capacity()!=old_cap||
           destination.size()!=1||destination[0].value!=1||life.alive!=living)return 9;
        v[1].fail=2;
        bool allocation_failure=false;
        living=life.alive;
        try {destination=v;} catch(const std::bad_alloc&){allocation_failure=true;}
        if(!allocation_failure||destination.data()!=old||destination.size()!=1||
           life.alive!=living)return 10;
        destination.assign(extras,extras+1);
        destination.insert(destination.begin(),a);
        if(destination.size()!=2||destination[0].value!=1||destination[1].value!=3)return 11;
        destination.erase(destination.begin());
        if(destination.size()!=1||destination[0].value!=3)return 12;
        bool length=false;
        try {destination.reserve(destination.max_size()+1);}
        catch(const std::length_error& e){length=std::string(e.what())=="selected vector capacity exceeds max_size";}
        if(!length||destination.size()!=1||destination[0].value!=3)return 13;
    }
    if(life.alive!=0||life.attempts<=life.copies||life.moves==0)return 14;
    {
        std::vector<DefaultBomb> bombs;
        DefaultBomb good;
        bombs.push_back(cx::rt::move(good));
        auto* old=bombs.data();auto cap=bombs.capacity();int live=default_alive;
        default_fail=true;bool caught=false;
        try {bombs.resize(5);}catch(int code){caught=code==23;}
        if(!caught||bombs.data()!=old||bombs.capacity()!=cap||bombs.size()!=1||
           default_alive!=live||bombs[0].value!=42)return 15;
        default_fail=false;bombs.resize(5);
        if(bombs.size()!=5||bombs[4].value!=42)return 16;
    }
    if(default_alive!=0)return 17;
    std::vector<unsigned int> scalars{17,25};
    if(scalars[0]+scalars[1]!=42)return 18;
    return 42;
}
