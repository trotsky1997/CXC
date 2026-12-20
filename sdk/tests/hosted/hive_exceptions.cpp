#include <hive>
#include <cassert>
#include <array>
#include <stdexcept>
struct Element {
    int id;
    inline static int live=0;
    explicit Element(int x):id(x){if(x==100)throw std::runtime_error("injected");++live;}
    Element(const Element& x):id(x.id){++live;}
    ~Element(){--live;}
};
int main(){
    {
        std::hive<Element> h;
        auto first=h.emplace(2);
        auto p=&*first;
        h.reserve(800);
        for(int i=0;i<100;++i)h.emplace(i);
        auto fail=[&](){
            try{h.emplace(100);return false;}
            catch(const std::runtime_error&){}
            return h.get_iterator(p)==first && p->id==2 && Element::live==int(h.size());};
        if(!fail() || h.size()!=101)return 1;
        auto q=std::next(h.begin());
        h.erase(q);
        if(!fail()||h.size()!=100)return 2;
        h.emplace(3);
        h.clear();
        if(Element::live!=0||!h.empty())return 3;
    }
    return Element::live!=0;
}
