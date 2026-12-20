#include <memory>
#include <string_view>
struct Counted {
    int* live;
    int* count;
    constexpr Counted(int& a,int& c):live(&a),count(&c){++*live;}
    constexpr Counted(Counted const& o):live(o.live),count(o.count) {
        if (++*count==4) throw 3;
        ++*live;
    }
    constexpr ~Counted(){--*live;}
};
constexpr bool check_cleanup() {
    int n=0, count=0;
    {
        Counted value(n,count);
        try { auto p=std::make_shared<Counted[]>(7,value);return false; }
        catch(int e){if(e!=3 || n!=1 || count!=4)return false;}
    }
    if(n!=0)return false;
    std::weak_ptr<int> w;
    try { std::shared_ptr<int> x(w); return false; }
    catch(std::bad_weak_ptr const& ex){return std::string_view(ex.what())=="bad_weak_ptr";}
    return false;
}
static_assert(check_cleanup());
int main(){return !check_cleanup();}
