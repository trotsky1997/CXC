// SPDX-License-Identifier: Apache-2.0
// Necessary parser callback transfer/exception-control prerequisite.
// The real CPS callback throws ParseLimit on limit exhaustion and catches
// outside JSON parsing. This probes that control/lifetime mechanism only;
// it does not substitute for the actual JSON/context/container bodies.
#include <cx/copyable_enum_callback.hpp>
enum class Event : std::uint8_t { object_start, key, value };
struct Record { int nodes; int limit; int unwound; };
struct ParseLimit { int code; int depth; };
struct Guard {
    Record* value;
    ~Guard() noexcept { ++value->unwound; }
};
struct LimitCallback {
    bool operator()(int depth, Event event, Record& value) const {
        Guard release{&value};
        if (value.nodes>=value.limit) throw ParseLimit{7,depth};
        ++value.nodes;
        return event!=Event::value;
    }
};
#if defined(CX_EXISTING_CALLBACK)
int main() {
    LimitCallback target{};
    cx::rt::copyable_enum_callback<Event,Record> callback;
    return callback.emplace(cx::rt::move(target)) ? 42 : 1;
}
#else
using Invoke = bool(*)(const void*,int,Event,Record&);
bool invoke_target(const void* ptr,int depth,Event event,Record& value) {
    return (*static_cast<const LimitCallback*>(ptr))(depth,event,value);
}
bool invoke_control(Invoke selected,const void* target,bool& result,int depth,Event event,Record& value) {
    const bool observed=selected(target,depth,event,value);
    result=observed;
    return true;
}
int main() {
    const LimitCallback original{};
    Record value{0,1,0};
    bool result=false;
    if (!invoke_control(&invoke_target,&original,result,1,Event::key,value) ||
        !result || value.nodes!=1 || value.unwound!=1) return 1;
    bool caught=false;
    try {
        invoke_control(&invoke_target,&original,result,3,Event::value,value);
        return 2;
    } catch (const ParseLimit& reason) {
        caught=reason.code==7 && reason.depth==3;
    }
    if (!caught || !result || value.nodes!=1 || value.unwound!=2) return 3;
    return 42;
}
#endif
