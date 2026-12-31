// SPDX-License-Identifier: Apache-2.0
#include <functional>
#include <utility>
struct Name { const char* bytes; unsigned length; };
struct Counters { int live=0,copies=0,moves=0,calls=0; };
struct Spell {
    Counters* count;
    Spell(Counters& c) noexcept:count(&c){++count->live;}
    Spell(const Spell& x) noexcept:count(x.count){++count->live;++count->copies;}
    Spell(Spell&& x) noexcept:count(x.count){++count->live;++count->moves;}
    ~Spell() noexcept {--count->live;}
    std::string operator()(const Name* n) const {
        ++count->calls;
        if(!n)throw 11;
        return std::string(n->bytes,n->length);
    }
};
using Function=std::function<std::string(const Name*)>;
int main() {
    Name name{"a\0z",3};
    Function empty;
    if(empty)return 1;
    try {empty(&name); return 2;} catch(const std::bad_function_call&) {}
    Counters c;
    {
        Spell source(c);
        Function target(source);
        Function copied(target);
        Function moved(std::move(copied));
        if(c.live!=3||c.moves!=1||c.copies!=2||!target||!moved||copied)return 3;
        auto text=moved(&name);
        if(text.size()!=3||text[0]!='a'||text[1]||text[2]!='z')return 4;
        try {target(nullptr);return 5;} catch(int n) {if(n!=11)return 6;}
        if(!target||target(&name)!=text||c.calls!=3)return 7;
    }
    if(c.live)return 8;
    Function lambda=[](const Name* n){return std::string(n->bytes,n->length);};
    if(!lambda||lambda(&name).size()!=3)return 9;
    return 42;
}
