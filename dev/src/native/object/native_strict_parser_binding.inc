// SPDX-License-Identifier: Apache-2.0
// Join the source-checked LowIR contracts to *existing* placed symbols,
// after selection. A lookup never materializes a missing definition.
bool BindNativeStrictParserMachine(const lowir::Program& p,const object::ObjectFile& obj,
    const std::vector<uint32_t>& ids,const std::vector<MachineFunctionRange>& ranges,
    NativeStrictParserAbi& result) {
    if(result.bound||!result.contracts||!parser_unit(p,*result.contracts)||ranges.size()!=7||
       ids.size()<p.symbols.size()||obj.strings.empty()||obj.strings.back())return false;
    const auto& c=*result.contracts;
    const auto* readers=c.readers.methods;
    NativeStrictParserMachinePlan plan;
    plan.data=readers[StringRoles::Data].symbol;
    plan.size=readers[StringRoles::Size].symbol;
    plan.storage_data=readers[StringRoles::StoreData].symbol;
    plan.storage_size=readers[StringRoles::StoreSize].symbol;
    plan.spelling=c.spelling.symbol;
    plan.matches=c.matches.symbol;
    plan.parse=c.parse.symbol;
    plan.heap_offset=c.readers.bytes_offset;
    plan.size_offset=c.readers.size_offset;
    plan.local_offset=c.readers.empty_offset;
    plan.vendor_start=c.vendor_start;
    plan.separator=c.separator;
    plan.linux_result=c.linux_result;
    std::unordered_set<uint32_t> placed;
    for(const auto& range:ranges) {
        const auto id=range.lowir_symbol,index=range.object_symbol;
        if(!parser_member(c,id)||!index||index>=obj.symbols.size()||ids[id]!=index||
           !placed.insert(index).second||range.transfers.owner!=id||range.transfers.calls.size()>514||
           range.transfers.arithmetic||!range.transfers.pairs.empty())return false;
        const auto& s=obj.symbols[index];
        if(s.type!=object::SymbolType::Function||s.name>=obj.strings.size()||
           std::string(obj.symbol_name(index))!=p.spelling(p.symbols[id].metadata.object))return false;
        std::size_t count=0;
        const auto edge=[&](uint32_t target,uint32_t site) {
            if(count>=range.transfers.calls.size()||site==lowir::kNoId)return false;
            const auto& call=range.transfers.calls[count++];
            return !call.tail&&call.target==target&&call.object_symbol==ids[target]&&
                   call.lowir_instruction==site;
        };
        if(id==plan.data||id==plan.size) {
            const bool data=id==plan.data;
            if(!edge(data?plan.storage_data:plan.storage_size,
                     readers[data?StringRoles::Data:StringRoles::Size].call))return false;
        } else if(id==plan.parse) {
            if(!edge(plan.data,c.data_call)||!edge(plan.size,c.size_call))return false;
            for(const auto& t:c.tests) {
                if(t.ordinal!=lowir::kNoId&&!edge(plan.spelling,t.spelling))return false;
                if(!edge(plan.matches,t.call))return false;
            }
        }
        if(count!=range.transfers.calls.size())return false;
    }
    std::unordered_map<uint32_t,uint32_t> literals;
    const auto bind=[&](uint32_t id,const std::string& text) {
        if(id>=p.symbols.size()||!ids[id]||ids[id]>=obj.symbols.size()||text.size()>255)return false;
        const auto& source=p.symbols[id];
        if(source.kind!=lowir::SymbolKind::GlobalDefinition||source.metadata.object||
           source.metadata.storage!=ir_model::GSM_READONLY||source.metadata.binding!=ir_model::SBM_INTERNAL||
           !source.name||source.name>=p.names.size())return false;
        const auto& s=obj.symbols[ids[id]];
        if(s.type!=object::SymbolType::Object||s.binding!=object::Binding::Local||
           s.visibility!=object::Visibility::Default||s.name>=obj.strings.size()||
           !s.section||s.section>=obj.sections.size()||s.size!=text.size()+1||
           std::string(obj.symbol_name(ids[id]))!=std::string("@")+p.spelling(source.name))return false;
        const auto& section=obj.sections[s.section];
        if(section.kind!=object::SectionKind::Rodata||section.group!=object::kNoGroup||
           !section.relocations.empty()||s.value>section.bytes.size()||s.size>section.bytes.size()-s.value||
           section.bytes[s.value+s.size-1])return false;
        for(std::size_t j=0;j<text.size();++j) {
            const auto value=static_cast<unsigned char>(text[j]);
            if(!value||value>127||value!=section.bytes[s.value+j])return false;
        }
        const auto key=literals.emplace(ids[id],id);
        return key.first->second==id;
    };
    for(std::size_t i=0;i<c.words.size();++i) {
        const auto symbol=c.spelling_literals[i];
        if((i+1<c.words.size()&&c.words[i].empty())||!bind(symbol,c.words[i]))return false;
        plan.spelling_literals.push_back(ids[symbol]);
    }
    for(const auto& t:c.tests) {
        ParserTest row;
        row.phase=ParserPhase(t.phase);
        row.offset_mode=ParserOffset(t.offset);
        row.exact=t.exact;row.group_end=t.group_end;
        row.result=t.result;row.prefix_length=t.prefix_length;
        if(t.ordinal==lowir::kNoId) {
            if(t.spelling!=lowir::kNoId||t.key.empty()||!bind(t.literal,t.key))return false;
            row.word_object=ids[t.literal];
        } else {
            if(t.ordinal>=c.words.size()-1||!t.key.empty()||t.literal!=lowir::kNoId||
               row.phase!=ParserPhase::Choice)return false;
            row.enum_value=t.ordinal;
        }
        plan.tests.push_back(row);
    }
    result.export_name_=p.spelling(p.symbols[plan.parse].metadata.object);
    result.placed_=&obj;
    result.machine=std::move(plan);
    result.bound=true;
    return true;
}
