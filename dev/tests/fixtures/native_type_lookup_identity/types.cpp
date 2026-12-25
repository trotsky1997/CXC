namespace left {
    struct Tag {};
    using I = int;
    using P = const I*;
    using L = I&;
    using A = I[4];
}
namespace stable = left;
using stable::Tag;
using Alias = stable::I;
using Ptr = stable::P;
using Ref = stable::L&&;
using Arr = const stable::A;
extern Alias first;
extern int first;
namespace right {
    struct Tag {};
    using I = long;
}
namespace relay { using namespace left; }
namespace join { using namespace left; using namespace relay; }
join::I joined;
