// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "regex_constants.hpp"
#if defined(CX_RT_NATIVE_REGEX)
#include <memory>
#include <vector>
#include <iterator>
#include <algorithm>
#include <compare>
#include <type_traits>
#include <utility>
#else
#include "memory.hpp"
#endif
#include <expected>
#include <limits>

namespace cx::detail::regex {
using std::size_t;
using namespace std::regex_constants;
enum character_mask:unsigned {space=1,digit=2,alpha=4,lower=8,upper=16,xdigit=32,blank=64,
    cntrl=128,punct=256,print=512,graph=1024,word=2048};
template<class C>constexpr unsigned scalar(C value)noexcept{return static_cast<unsigned>(static_cast<std::make_unsigned_t<C>>(value));}
template<class C>constexpr C fold(C value)noexcept{return value>=C('A')&&value<=C('Z')?C(value+C('a'-'A')):value;}
template<class C>constexpr unsigned classify(C value)noexcept{
    const unsigned c=scalar(value);unsigned result=0;
    if(c>127)return 0;
    if(c==' '||(c>=9&&c<=13))result|=space;
    if(c==' '||c==9)result|=blank;
    if(c<32||c==127)result|=cntrl;
    if(c>=32&&c<=126)result|=print;
    if(c>=33&&c<=126)result|=graph;
    if(c>='0'&&c<='9')result|=digit|xdigit|word;
    if(c>='a'&&c<='z')result|=alpha|lower|word;
    if(c>='A'&&c<='Z')result|=alpha|upper|word;
    if((c>='a'&&c<='f')||(c>='A'&&c<='F'))result|=xdigit;
    if(c=='_')result|=word;
    if((result&graph)&&!(result&(alpha|digit)))result|=punct;
    return result;
}
template<class C>unsigned class_name(std::basic_string_view<C> name,bool insensitive=false){
    auto equal=[&](const char* word){size_t i=0;while(word[i]){if(i==name.size()||fold(name[i])!=C(word[i]))return false;++i;}return i==name.size();};
    unsigned mask=0;
    if(equal("alnum"))mask=alpha|digit;else if(equal("alpha"))mask=alpha;else if(equal("blank"))mask=blank;
    else if(equal("cntrl"))mask=cntrl;else if(equal("digit")||equal("d"))mask=digit;else if(equal("graph"))mask=graph;
    else if(equal("lower"))mask=lower;else if(equal("print"))mask=print;else if(equal("punct"))mask=punct;
    else if(equal("space")||equal("s"))mask=space;else if(equal("upper"))mask=upper;
    else if(equal("xdigit"))mask=xdigit;else if(equal("word")||equal("w"))mask=word;
    if(insensitive&&(mask&(lower|upper)))mask|=lower|upper;
    return mask;
}
template<class C>struct character_set {
    struct range {C first,last;};
    struct predicate {unsigned mask;bool inverted;};
    std::vector<range> ranges;
    std::vector<predicate> predicates;
    bool inverted=false;
    bool matches(C value,bool insensitive)const noexcept{
        bool matched=false;
        for(auto item:ranges){
            const auto first=scalar(item.first),last=scalar(item.last);auto contains=[&](C candidate){auto selected=scalar(candidate);return selected>=first&&selected<=last;};
            if(contains(value)){matched=true;break;}
            if(insensitive){const auto lowered=fold(value);if(contains(lowered)||((classify(lowered)&lower)&&contains(C(lowered-C('a'-'A'))))){matched=true;break;}}
        }
        if(!matched)for(auto item:predicates){unsigned mask=item.mask;if(insensitive&&(mask&(lower|upper)))mask|=lower|upper;bool yes=(classify(value)&mask)!=0;if(item.inverted?!yes:yes){matched=true;break;}}
        return inverted?!matched:matched;
    }
};
enum class opcode:unsigned char {character,any,character_class,begin,end,boundary,backreference,save,clear,split,jump,mark,progress,accept};
template<class C>struct instruction {opcode op=opcode::accept;size_t first=0,second=0;C value{};};
template<class C>struct program {
    std::basic_string<C> pattern;
    syntax_option_type flags=ECMAScript;
    cx::regex::limits budget;
    std::vector<instruction<C>> code;
    std::vector<character_set<C>> classes;
    size_t groups=0,marks=0;
};
enum class node_kind:unsigned char {empty,literal,any,character_class,begin,end,boundary,backreference,sequence,alternate,repeat,capture};
template<class C>struct node {
    node_kind kind=node_kind::empty;
    C value{};
    size_t index=0,minimum=0,maximum=0,first_capture=0,last_capture=0;
    bool greedy=true;
    std::vector<size_t> children;
};
template<class C>class parser {
    using view=std::basic_string_view<C>;
    view text_;size_t pos_=0;
    program<C>& target_;
    std::vector<node<C>> nodes_;
    std::vector<unsigned char> closed_{1};
    error_type error_=no_error;
    void fail(error_type error){if(error_==no_error)error_=error;}
    bool take(char value){if(pos_<text_.size()&&text_[pos_]==C(value)){++pos_;return true;}return false;}
    static bool decimal(C value){return value>=C('0')&&value<=C('9');}
    size_t push(node<C> value){
        if(error_!=no_error)return 0;
        if(nodes_.size()>=target_.budget.pattern_units){fail(error_space);return 0;}
        for(auto child:value.children){const auto& nested=nodes_[child];if(nested.first_capture&&(!value.first_capture||nested.first_capture<value.first_capture))value.first_capture=nested.first_capture;if(nested.last_capture>value.last_capture)value.last_capture=nested.last_capture;}
        nodes_.push_back(std::move(value));return nodes_.size()-1;
    }
    size_t compose(node_kind kind,std::vector<size_t> children){
        if(children.empty())return push({});if(children.size()==1)return children[0];
        node<C> result;result.kind=kind;result.children=std::move(children);return push(std::move(result));
    }
    unsigned hex(unsigned count){
        unsigned result=0;
        while(count--){
            if(pos_==text_.size()){fail(error_escape);return 0;}
            unsigned digit_value=0;auto c=text_[pos_++];
            if(c>=C('0')&&c<=C('9'))digit_value=unsigned(c-C('0'));
            else if(fold(c)>=C('a')&&fold(c)<=C('f'))digit_value=unsigned(fold(c)-C('a'))+10;
            else {fail(error_escape);return 0;}
            result=(result<<4)|digit_value;
        }
        if constexpr(sizeof(C)==1)if(result>std::numeric_limits<std::make_unsigned_t<C>>::max()){fail(error_escape);return 0;}
        return result;
    }
    struct escaped {C value{};unsigned mask=0;bool inverted=false,boundary=false,reference=false;size_t index=0;};
    escaped escape(bool in_class){
        escaped result;
        if(pos_==text_.size()){fail(error_escape);return result;}
        const C value=text_[pos_++];
        if(value==C('d')||value==C('D')||value==C('s')||value==C('S')||value==C('w')||value==C('W')){
            const C selected=fold(value);result.mask=selected==C('d')?digit:selected==C('s')?space:word;result.inverted=value!=selected;return result;
        }
        if(!in_class&&(value==C('b')||value==C('B'))){result.boundary=true;result.inverted=value==C('B');return result;}
        if(!in_class&&value>=C('1')&&value<=C('9')){
            size_t id=size_t(value-C('0'));
            while(pos_<text_.size()&&decimal(text_[pos_])){if(id>target_.budget.captures/10){fail(error_backref);return result;}id=id*10+size_t(text_[pos_++]-C('0'));}
            if(id>=closed_.size()||!closed_[id])fail(error_backref);result.reference=true;result.index=id;return result;
        }
        switch(static_cast<unsigned>(value)){
        case 'n':result.value=C('\n');break;case 'r':result.value=C('\r');break;case 't':result.value=C('\t');break;
        case 'f':result.value=C('\f');break;case 'v':result.value=C('\v');break;case 'b':result.value=C('\b');break;
        case '0':result.value=C(0);if(pos_<text_.size()&&decimal(text_[pos_]))fail(error_escape);break;
        case 'x':result.value=static_cast<C>(hex(2));break;case 'u':result.value=static_cast<C>(hex(4));break;
        case 'c':if(pos_==text_.size()||!(classify(text_[pos_])&alpha))fail(error_escape);else result.value=C(scalar(text_[pos_++])&31);break;
        default:if((classify(value)&alpha)||(classify(value)&digit))fail(error_escape);else result.value=value;break;
        }
        return result;
    }
    size_t square(){
        character_set<C> result;result.inverted=take('^');bool closed=false;
        while(error_==no_error&&pos_<text_.size()){
            if(take(']')){closed=true;break;}
            if(text_[pos_]==C('[')&&pos_+1<text_.size()&&text_[pos_+1]==C(':')){
                pos_+=2;const auto start=pos_;while(pos_+1<text_.size()&&!(text_[pos_]==C(':')&&text_[pos_+1]==C(']')))++pos_;
                if(pos_+1>=text_.size()){fail(error_brack);break;}
                const auto mask=class_name(text_.substr(start,pos_-start));pos_+=2;
                if(!mask){fail(error_ctype);break;}
                if(pos_+1<text_.size()&&text_[pos_]==C('-')&&text_[pos_+1]!=C(']')){fail(error_range);break;}
                result.predicates.push_back({mask,false});continue;
            }
            if(text_[pos_]==C('[')&&pos_+1<text_.size()&&(text_[pos_+1]==C('.')||text_[pos_+1]==C('='))){fail(error_collate);break;}
            escaped first;if(take('\\'))first=escape(true);else first.value=text_[pos_++];
            if(first.mask){
                if(pos_+1<text_.size()&&text_[pos_]==C('-')&&text_[pos_+1]!=C(']')){fail(error_range);break;}
                result.predicates.push_back({first.mask,first.inverted});continue;
            }
            if(pos_+1<text_.size()&&text_[pos_]==C('-')&&text_[pos_+1]!=C(']')){
                ++pos_;escaped last;if(take('\\'))last=escape(true);else last.value=text_[pos_++];
                if(last.mask||scalar(first.value)>scalar(last.value)){fail(error_range);break;}
                result.ranges.push_back({first.value,last.value});
            }else result.ranges.push_back({first.value,first.value});
        }
        if(!closed)fail(error_brack);
        node<C> part;part.kind=node_kind::character_class;part.index=target_.classes.size();target_.classes.push_back(std::move(result));return push(std::move(part));
    }
    size_t atom(size_t depth){
        node<C> part;
        if(pos_==text_.size())return push(std::move(part));
        const C value=text_[pos_++];
        if(value==C('(')){
            if(depth>=target_.budget.nesting){fail(error_stack);return 0;}
            bool captured=(target_.flags&nosubs)==syntax_option_type(0);
            if(take('?')){if(take(':'))captured=false;else {fail(error_paren);return 0;}}
            size_t group=0;
            if(captured){if(target_.groups>=target_.budget.captures){fail(error_space);return 0;}group=++target_.groups;closed_.push_back(0);}
            auto child=expression(depth+1);
            if(!take(')'))fail(error_paren);
            if(!captured)return child;
            closed_[group]=1;part.kind=node_kind::capture;part.index=group;part.first_capture=part.last_capture=group;part.children.push_back(child);return push(std::move(part));
        }
        if(value==C('['))return square();
        if(value==C('\\')){
            auto value=escape(false);
            if(value.mask){character_set<C> set;set.predicates.push_back({value.mask,value.inverted});part.kind=node_kind::character_class;part.index=target_.classes.size();target_.classes.push_back(std::move(set));}
            else if(value.boundary){part.kind=node_kind::boundary;part.index=value.inverted?1:0;}
            else if(value.reference){part.kind=node_kind::backreference;part.index=value.index;}
            else {part.kind=node_kind::literal;part.value=value.value;}
        }else if(value==C('.'))part.kind=node_kind::any;
        else if(value==C('^'))part.kind=node_kind::begin;
        else if(value==C('$'))part.kind=node_kind::end;
        else if(value==C('*')||value==C('+')||value==C('?'))fail(error_badrepeat);
        else if(value==C('{')||value==C('}'))fail(error_brace);
        else {part.kind=node_kind::literal;part.value=value;}
        return push(std::move(part));
    }
    size_t decimal_bound(){
        if(pos_==text_.size()||!decimal(text_[pos_])){fail(error_badbrace);return 0;}
        size_t value=0;
        while(pos_<text_.size()&&decimal(text_[pos_])){
            const auto digit_value=size_t(text_[pos_++]-C('0'));
            if(value>target_.budget.repeat/10 || (value==target_.budget.repeat/10&&digit_value>target_.budget.repeat%10)){fail(error_space);return 0;}
            value=value*10+digit_value;
        }return value;
    }
    size_t repeated(size_t depth){
        auto child=atom(depth);if(error_!=no_error)return 0;
        node<C> part;part.kind=node_kind::repeat;part.children.push_back(child);
        if(take('*')){part.minimum=0;part.maximum=size_t(-1);}
        else if(take('+')){part.minimum=1;part.maximum=size_t(-1);}
        else if(take('?')){part.minimum=0;part.maximum=1;}
        else if(take('{')){
            part.minimum=decimal_bound();part.maximum=part.minimum;
            if(take(','))part.maximum=pos_<text_.size()&&decimal(text_[pos_])?decimal_bound():size_t(-1);
            if(!take('}'))fail(error_badbrace);if(part.minimum>part.maximum)fail(error_badbrace);
        }else return child;
        const auto kind=nodes_[child].kind;if(kind==node_kind::begin||kind==node_kind::end||kind==node_kind::boundary)fail(error_badrepeat);
        if(take('?'))part.greedy=false;return push(std::move(part));
    }
    size_t expression(size_t depth){
        std::vector<size_t> alternatives;
        do{
            std::vector<size_t> sequence;
            while(error_==no_error&&pos_<text_.size()&&text_[pos_]!=C('|')&&text_[pos_]!=C(')'))sequence.push_back(repeated(depth));
            if(error_!=no_error)return 0;alternatives.push_back(compose(node_kind::sequence,std::move(sequence)));
        }while(error_==no_error&&take('|'));
        return compose(node_kind::alternate,std::move(alternatives));
    }
    size_t emit(instruction<C> value){
        if(error_!=no_error)return size_t(-1);
        if(target_.code.size()>=target_.budget.instructions){fail(error_space);return size_t(-1);}
        target_.code.push_back(value);return target_.code.size()-1;
    }
    void clear_child(const node<C>& child){if(child.first_capture)emit({opcode::clear,2*child.first_capture,2*child.last_capture+2});}
    void compile(size_t index){
        if(error_!=no_error)return;const auto& part=nodes_[index];
        switch(part.kind){
        case node_kind::empty:return;
        case node_kind::literal:emit({opcode::character,0,0,part.value});return;
        case node_kind::any:emit({opcode::any});return;
        case node_kind::character_class:emit({opcode::character_class,part.index});return;
        case node_kind::begin:emit({opcode::begin});return;
        case node_kind::end:emit({opcode::end});return;
        case node_kind::boundary:emit({opcode::boundary,part.index});return;
        case node_kind::backreference:emit({opcode::backreference,part.index});return;
        case node_kind::capture:emit({opcode::save,2*part.index});compile(part.children[0]);emit({opcode::save,2*part.index+1});return;
        case node_kind::sequence:for(auto child:part.children)compile(child);return;
        case node_kind::alternate:{
            std::vector<size_t> exits;
            for(size_t i=0;i<part.children.size();++i){
                const bool last=i+1==part.children.size();size_t split=0;
                if(!last){split=emit({opcode::split});if(error_!=no_error)return;target_.code[split].first=target_.code.size();}
                compile(part.children[i]);if(error_!=no_error)return;
                if(!last){exits.push_back(emit({opcode::jump}));if(error_!=no_error)return;target_.code[split].second=target_.code.size();}
            }
            for(auto exit:exits)target_.code[exit].first=target_.code.size();return;
        }
        case node_kind::repeat:{
            const auto& child=nodes_[part.children[0]];
            for(size_t i=0;i<part.minimum&&error_==no_error;++i){clear_child(child);compile(part.children[0]);}
            if(error_!=no_error)return;
            std::vector<size_t> exits;
            const auto optional=part.maximum==size_t(-1)?size_t(1):part.maximum-part.minimum;
            for(size_t i=0;i<optional&&error_==no_error;++i){
                const auto split=emit({opcode::split});if(error_!=no_error)return;
                const auto body=target_.code.size();clear_child(child);
                const auto mark=target_.marks++;emit({opcode::mark,mark});compile(part.children[0]);emit({opcode::progress,mark});
                if(part.maximum==size_t(-1))emit({opcode::jump,split});
                if(error_!=no_error)return;
                if(part.greedy)target_.code[split].first=body;else target_.code[split].second=body;
                exits.push_back(split);
            }
            for(auto split:exits){if(part.greedy)target_.code[split].second=target_.code.size();else target_.code[split].first=target_.code.size();}return;
        }
        }
    }
public:
    parser(program<C>& target):text_(target.pattern.data(),target.pattern.size()),target_(target){}
    error_type build(){
        auto root=expression(0);if(pos_!=text_.size()&&error_==no_error)fail(error_paren);
        if(error_==no_error){emit({opcode::save,0});compile(root);emit({opcode::save,1});emit({opcode::accept});}
        return error_;
    }
};
template<class C>
std::expected<std::shared_ptr<const program<C>>,error_type> compile(std::basic_string_view<C> pattern,syntax_option_type flags,cx::regex::limits limits={}){
    constexpr unsigned grammar=unsigned(ECMAScript)|unsigned(basic)|unsigned(extended)|unsigned(awk)|unsigned(grep)|unsigned(egrep);
    const auto selected=unsigned(flags)&grammar;
    if(selected&&selected!=unsigned(ECMAScript))return std::unexpected(error_ctype);
    if((flags&collate)!=syntax_option_type(0))return std::unexpected(error_collate);
    if(unsigned(flags)&~(grammar|unsigned(icase)|unsigned(nosubs)|unsigned(optimize)|unsigned(collate)|unsigned(multiline)))return std::unexpected(error_ctype);
    if(pattern.size()>limits.pattern_units)return std::unexpected(error_space);
    auto result=std::make_shared<program<C>>();result->pattern=std::basic_string<C>(pattern);result->flags=flags;result->budget=limits;
    parser<C> builder(*result);auto error=builder.build();if(error!=no_error)return std::unexpected(error);
    return std::shared_ptr<const program<C>>(std::move(result));
}
}
