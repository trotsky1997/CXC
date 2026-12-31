// SPDX-License-Identifier: Apache-2.0
// Included after StrictIntegralSource. The closed initialized graph proves
// types, exact cells, use/def, alias disjointness and forward edges. Here we
// independently prove total arithmetic on every path, before selection.
// No summary is imported from the source or inferred from a symbol name.
struct StrictIntegralNumbers {
    using K=cxc::gpu_compile::NativeIntegralKind;
    using Row=cxc::gpu_compile::NativeIntegralFunction;
    using O=lowir::Opcode;
    using B=lowir::BinaryOp;
    using V=lowir::ValueKind;
    using Id=lowir::SymbolId;
    static constexpr auto missing=lowir::kNoId;
    enum : uint8_t { nz=1, small=2 };
    // An origin denotes an immutable SSA value. A by-value record parameter
    // also owns a single immutable word at offset zero. A mutable output,
    // even if reloaded twice, is never assigned a persistent field origin.
    struct Value {
        uint64_t bits=0;
        uint32_t origin=missing,subject=missing,record=missing,field=missing;
        uint8_t yes=0,no=0;
        bool literal=false;
    };
    struct Frame {
        std::vector<Value> temps,slots;
        std::vector<uint8_t> facts;
        uint32_t block;
        bool knows(Value v,uint8_t k) const {
            if(v.literal)return k==nz?v.bits!=0:v.bits<64;
            return v.origin!=missing&&(facts[v.origin]&k)!=0;
        }
    };
    const lowir::Program& program;
    StrictIntegral& graph;
    NativeStrictReport& report;
    std::unordered_set<Id> done,active,preserves_nonzero;

    bool charge(std::size_t cost) {
        auto& steps=report.integral.lowir_work;
        if(cost>(1u<<20)-steps)return false;
        steps+=cost;return true;
    }
    bool walk(const lowir::FunctionBody& body,const Row& row,bool assume_nonzero,bool& post) {
        const auto cost=body.slots.size()+body.temps.size()+1;
        if(!charge(cost))return false;
        Frame initial;
        initial.temps.resize(body.temps.size());initial.slots.resize(body.slots.size());
        initial.facts.resize(body.temps.size());initial.block=body.layout.front();
        for(uint32_t p=0;p<body.parameter_count;++p)
            if(row.parameters[p]==K::word)initial.temps[p].origin=p;
        if(assume_nonzero)initial.facts[0]=nz;
        std::vector<Frame> queue;
        queue.push_back(std::move(initial));
        bool returned=false;
        post=true;
        while(!queue.empty()) {
            auto state=std::move(queue.back());queue.pop_back();
            const auto get=[&](lowir::Value v) {
                Value result;
                if(v.is(V::Temp))return state.temps[v.index];
                if(v.is(V::Integer)) {
                    result.bits=body.literals[v.index].low;
                    result.literal=true;
                }
                return result;
            };
            const auto push=[&](lowir::Value target,Value condition,uint8_t bits) {
                if(!charge(cost))return false;
                queue.push_back(state);
                auto& next=queue.back();
                next.block=target.index;
                if(condition.subject!=missing)next.facts[condition.subject]|=bits;
                return true;
            };
            const auto& block=body.blocks[state.block];
            for(auto id=block.first;;) {
                if(!charge(1))return false;
                const auto& ins=body.instructions[id];
                const auto x=ins.ops[0],y=ins.ops[1];
                const Value a=get(x),b=get(y);
                Value result;
                result.origin=ins.result;
                if(id==block.last) {
                    switch(ins.op) {
                    case O::Return:
                        returned=true;
                        if(!state.knows(a,nz))post=false;
                        break;
                    case O::Jump:if(!push(x,{},0))return false;break;
                    case O::Branch:
                        if(!push(y,a,a.yes)||!push(ins.ops[2],a,a.no))return false;
                        break;
                    case O::Switch:
                        if(!push(y,{},0))return false;
                        for(unsigned n=1;n<ins.extra_count;n+=2)
                            if(!push(body.operands[ins.extra_first+n],{},0))return false;
                        break;
                    default:return false;
                    }
                    break;
                }
                switch(ins.op) {
                case O::Store:
                    if(y.is(V::Slot))state.slots[y.index]=a;
                    break;
                case O::CopyObject:break;
                case O::Addr:
                    if(x.is(V::Slot)&&x.index<row.parameters.size()&&row.parameters[x.index]==K::record)
                        result.record=x.index;
                    break;
                case O::Index:
                    if(a.record!=missing&&b.literal&&b.bits==0)result.field=a.record;
                    break;
                case O::Load:
                    if(x.is(V::Slot))result=state.slots[x.index];
                    else if(a.field!=missing)result.origin=a.field;
                    break;
                case O::Compare:
                    if(ins.type==lowir::Type::scalar(lowir::TypeKind::I64)&&b.literal&&a.origin!=missing) {
                        using P=lowir::ComparePredicate;
                        result.subject=a.origin;
                        switch(static_cast<P>(ins.sub)) {
                        case P::Eq:if(!b.bits)result.no=nz;break;
                        case P::Ne:if(!b.bits)result.yes=nz;break;
                        case P::Uge:if(b.bits<=64)result.no=small;break;
                        case P::Ult:if(b.bits<=64)result.yes=small;break;
                        case P::Ule:if(b.bits<64)result.yes=small;break;
                        default:return false;
                        }
                    }
                    break;
                case O::Convert:
                    // SExt sources in this graph are nonnegative literals.
                    // Never propagate a wrapped origin through narrowing.
                    if(ins.type==lowir::Type::scalar(lowir::TypeKind::U32)&&!state.knows(a,small))
                        return fail(body,ins,"narrowed shift count has no proven bound below 64");
                    result=a;
                    break;
                case O::Unary:break;
                case O::Binary:
                    switch(static_cast<B>(ins.sub)) {
                    case B::UDiv:case B::UMod:
                        if(!state.knows(b,nz))
                            return fail(body,ins,"divisor lacks a nonzero proof on every incoming path");
                        break;
                    case B::Shl:case B::UShr:
                        if(!state.knows(b,small))
                            return fail(body,ins,"shift distance can reach or exceed 64");
                        break;
                    case B::Sub:
                        // In Z/2^64Z, 0 - x is zero iff x is zero.
                        if(a.literal&&!a.bits&&state.knows(b,nz))state.facts[ins.result]|=nz;
                        break;
                    case B::Add:case B::Mul:case B::Xor:case B::And:case B::Or:break;
                    default:return false;
                    }
                    break;
                case O::Call:
                    if(preserves_nonzero.count(x.index)&&ins.extra_count==1&&
                       state.knows(get(body.operands[ins.extra_first]),nz))state.facts[ins.result]|=nz;
                    break;
                default:return false;
                }
                if(ins.result!=missing)state.temps[ins.result]=result;
                id=ins.next;
            }
        }
        return returned;
    }
    bool fail(const lowir::FunctionBody& body,const lowir::Instruction& ins,const char* message) {
        const auto loc=body.location_of(ins);
        const auto file=loc.file&&loc.file<program.names.size()?std::string(program.spelling(loc.file)):std::string{};
        report.findings.push_back({"CXN0001",message,file,loc.line,loc.column,true});
        return false;
    }

    bool visit(Id symbol) {
        if(done.count(symbol))return true;
        if(!active.insert(symbol).second||!graph.table.functions.count(symbol))return false;
        const auto& row=graph.table.functions.at(symbol);
        for(const auto& call:row.calls)if(!visit(call.target))return false;
        using R=native::NativeStrictArithmeticRole;
        auto role=row.aggregate?R::Aggregate:R::Value;
        if(!row.parameters.empty()) {
            if(row.parameters.back()==K::out_word)role=R::WordOutput;
            if(row.parameters.back()==K::out_record)role=R::PairOutput;
        }
        native::NativeStrictArithmeticFunction physical{symbol,role};
        const auto& body=*program.functions[program.symbols[symbol].detail].body;
        if(!charge(body.instructions.size()))return false;
        const auto bound=graph.operations.find(symbol);
        bool needs_path=false;
        std::size_t count=0;
        for(lowir::InstId id=0;id<body.instructions.size();++id) {
            const auto& ins=body.instructions[id];
            const bool narrowing=ins.op==O::Convert&&ins.type==lowir::Type::scalar(lowir::TypeKind::U32);
            if(ins.op!=O::Binary&&!narrowing)continue;
            if(bound==graph.operations.end()||!bound->second.count(id))return false;
            ++count;
            if(narrowing){needs_path=true;continue;}
            switch(static_cast<B>(ins.sub)) {
            case B::UDiv:case B::UMod:++physical.divisions;needs_path=true;break;
            case B::UShr:++physical.right_shifts;needs_path=true;break;
            case B::Shl:++physical.left_shifts;needs_path=true;break;
            case B::Add:case B::Sub:case B::Mul:case B::And:case B::Or:case B::Xor:break;
            default:return false;
            }
        }
        if(bound!=graph.operations.end()&&count!=bound->second.size())return false;
        // Every hazard is first checked for arbitrary inputs. A conditional
        // transfer can never discharge the same function's general proof.
        bool post=false;
        if(needs_path&&!walk(body,row,false,post))return false;
        if(row.result==K::word&&row.parameters.size()==1&&row.parameters[0]==K::word) {
            if(!walk(body,row,true,post))return false;
            if(post)preserves_nonzero.insert(symbol);
        }
        auto& out=report.integral;
        out.lowir_operations+=count;
        out.lowir_divisions+=physical.divisions;
        out.lowir_left_shifts+=physical.left_shifts;
        out.lowir_right_shifts+=physical.right_shifts;
        graph.abi.functions.push_back(physical);
        active.erase(symbol);
        return done.insert(symbol).second;
    }
    bool prove() {
        if(!graph.abi.functions.empty()||graph.by_index.size()!=program.functions.size())return false;
        for(uint32_t n=0;n<program.functions.size();++n)
            if(!graph.by_index.contains(n)||!visit(graph.by_index.at(n)))return false;
        return done.size()==graph.table.functions.size()&&report.integral_source_proved();
    }
};
