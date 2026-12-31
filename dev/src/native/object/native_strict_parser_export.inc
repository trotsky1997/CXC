// SPDX-License-Identifier: Apache-2.0
// A provider process cannot transfer this capability through a manifest,
// filename or symbol name. Issue it only while its complete placement is
// still live. The driver controls the enclosing safety and ownership gate.
NativeStrictParserEntry NativeStrictParserEntry::observe(const object::ObjectFile& object,const ObjectStats& stats) {
    const auto* binding=stats.parser_abi;
    if(!binding||binding->placed_!=&object||!binding->bound||binding->export_name_.empty()||
       !binding->contracts||stats.parser_forward||!stats.strict_machine||stats.arithmetic_abi||
       stats.candidate_machine||stats.abi_functions!=7||stats.retained_machine_ranges.size()!=7||
       !stats.pruned_machine_symbols.empty()||stats.abi_stack_arguments||stats.abi_stack_argument_bytes||
       stats.abi_register_arguments!=stats.abi_parameter_checks)return {};
    const auto& plan=binding->machine;
    const auto& contracts=*binding->contracts;
    const auto proof=ValidateNativeStrictParserMachine(object,stats.retained_machine_ranges,plan);
    if(!proof.supported()||proof.functions!=7||proof.transfer_plan_checks!=7||
       proof.direct_transfer_checks!=stats.abi_calls||plan.parse!=contracts.parse.symbol||
       plan.tests.size()!=contracts.tests.size()||
       plan.spelling_literals.size()!=contracts.words.size())return {};
    // The physical reader has established each literal's section and
    // trailing NUL. Recheck its contents at the point of export too.
    const auto word=[&](uint32_t id,const std::string& bytes) {
        if(!id||id>=object.symbols.size()||bytes.size()>255)return false;
        const auto& symbol=object.symbols[id];
        if(symbol.size!=bytes.size()+1||!symbol.section||symbol.section>=object.sections.size())return false;
        const auto& data=object.sections[symbol.section].bytes;
        if(symbol.value>data.size()||symbol.size>data.size()-symbol.value||
           data[symbol.value+bytes.size()])return false;
        for(std::size_t i=0;i<bytes.size();++i)
            if(data[symbol.value+i]!=static_cast<unsigned char>(bytes[i]))return false;
        return true;
    };
    for(std::size_t i=0;i<contracts.words.size();++i)
        if(!word(plan.spelling_literals[i],contracts.words[i]))return {};
    for(std::size_t i=0;i<contracts.tests.size();++i) {
        const auto& row=plan.tests[i];
        if(row.word_object!=UINT32_MAX&&!word(row.word_object,contracts.tests[i].key))return {};
    }
    for(const auto& range:stats.retained_machine_ranges)if(range.lowir_symbol==plan.parse) {
        if(binding->export_name_!=object.symbol_name(range.object_symbol))return {};
        NativeStrictParserEntry token;
        token.name_=binding->export_name_;return token;
    }
    return {};
}
