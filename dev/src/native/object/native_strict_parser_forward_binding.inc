// SPDX-License-Identifier: Apache-2.0
NativeStrictAbiResult ValidateNativeStrictParserForwardAbi(const lowir::Program& p,uint32_t id,
    const Function& function,const NativeStrictParserForward& forward) {
    return Check(p,id,function,nullptr,nullptr,nullptr,nullptr).run(nullptr,&forward);
}
bool BindNativeStrictParserForward(const lowir::Program& p,const object::ObjectFile& obj,
    const std::vector<uint32_t>& ids,const std::vector<MachineFunctionRange>& ranges,
    NativeStrictParserForward& forward) {
    if(!forward_unit(p,forward)||ids.size()<p.symbols.size()||ranges.size()!=1||
       obj.strings.empty()||obj.strings.back()||forward.caller_object!=UINT32_MAX||
       forward.target_object!=UINT32_MAX||!forward.caller_name.empty())return false;
    const auto& a=*forward.lowir;
    const auto& range=ranges.front();
    const auto source=ids[a.caller],target=ids[a.target];
    if(!source||!target||source==target||source>=obj.symbols.size()||target>=obj.symbols.size()||
       range.object_symbol!=source||range.lowir_symbol!=a.caller||
       range.transfers.owner!=a.caller||range.transfers.calls.size()!=1)return false;
    const auto& transfer=range.transfers.calls.front();
    const auto& caller=obj.symbols[source];
    const auto& callee=obj.symbols[target];
    if(transfer.target!=a.target||transfer.tail||transfer.instruction||
       transfer.lowir_instruction!=a.call||transfer.object_symbol!=target||
       caller.name>=obj.strings.size()||callee.name>=obj.strings.size()||
       caller.binding!=object::Binding::Global||caller.type!=object::SymbolType::Function||
       callee.binding!=object::Binding::Global||callee.type!=object::SymbolType::Function||
       caller.section!=range.section||callee.section!=object::kUndefinedSection||
       std::string(obj.symbol_name(source))!=p.spelling(a.caller_object)||
       forward.provider->name()!=obj.symbol_name(target))return false;
    forward.caller_object=source;forward.target_object=target;
    forward.placed_=&obj;forward.provider_=forward.provider;forward.lowir_=forward.lowir;
    forward.caller_name=p.spelling(a.caller_object);forward.bound=true;
    return true;
}
