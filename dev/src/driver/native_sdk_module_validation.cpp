// SPDX-License-Identifier: Apache-2.0
#include "driver/native_sdk_module_validation.h"
#include "native/link/link_input_validation.h"
#include "native/object/elf_object.h"
#include <map>
#include <iterator>
#include <set>
#include <utility>

namespace driver {
bool validate_native_sdk_module(const std::vector<uint8_t>& bmi_image,
    const std::vector<uint8_t>& object_image,std::vector<NativeModuleBmiRecord>& exports,
    uint64_t& records,std::string& error,bool core)
{
    exports.clear();records=0;error.clear();
    auto reject=[&](std::string reason){error=std::move(reason);return false;};
    if(bmi_image.empty()||object_image.empty()||bmi_image.size()>kNativeSdkModuleFileLimit||
       object_image.size()>kNativeSdkModuleFileLimit)
        return reject("module BMI/object extent exceeds native SDK component bounds");
    NativeModuleBmi bmi;NativeModuleBmiWork work;
    if(!decode_native_module_bmi(bmi_image,bmi,work,error))return false;
    // The real BMI decoder has already checked Linux-x64, bounded record
    // format, actual source coordinates and C linkage name identity.
    if(bmi.module!=(core?"cx.core":"cx.sdk")||bmi.edition!=23||bmi.exports.size()!=2||
       work.records!=2||bmi.typed_declarations!=2||bmi.private_functions!=0)
        return reject("module BMI identity, C++ edition or declaration inventory mismatch");
    const std::set<std::string> expected=core?std::set<std::string>{"cx_core_byte_in_range","cx_core_capacity_in_range"}:std::set<std::string>{"cx_sdk_min","cx_sdk_max"};
    std::set<std::string> declarations;
    for(const auto& record:bmi.exports)
        if(!expected.contains(record.name)||record.symbol!=record.name||
           !record.is_noexcept||(core ? (record.result!=3 || record.parameters!=std::vector<uint8_t>{static_cast<uint8_t>(record.name=="cx_core_byte_in_range"?2:1)}) :
           (record.result!=1||record.parameters!=std::vector<uint8_t>{1,1}))||
           !declarations.insert(record.symbol).second)
            return reject("module BMI exported typed signature mismatch: "+record.name);
    if(declarations!=expected)return reject("module BMI required exports are missing");

    using namespace native::object;
    ObjectFile object;object.path=core?"cx.core.obj":"cx.sdk.obj";
    if(!decode_elf_object(object_image,object,error))return false;
    if(object.architecture!=target_model::Architecture::X86_64)
        return reject("module object target is not Linux x86-64 ELF");
    native::link::LinkInputValidationStats checked;
    if(!native::link::validate_x86_link_input(object,checked,error))return false;
    if(!object.groups.empty())return reject("module object contains unexpected COMDAT material");
    for(const auto& section:object.sections)
        if(section.kind==SectionKind::TlsData||section.kind==SectionKind::TlsBss||
           section.kind==SectionKind::InitArray||section.kind==SectionKind::FiniArray||
           ((section.kind==SectionKind::Data||section.kind==SectionKind::Bss)&&section.size!=0))
            return reject("module object contains unsupported runtime state material");
    struct Body {uint32_t section;uint64_t offset,size;};
    std::map<std::string,Body> definitions;
    for(size_t i=1;i<object.symbols.size();++i) {
        const auto& symbol=object.symbols[i];
        if(symbol.binding==Binding::Local) {
            if(symbol.type==SymbolType::Function)
                return reject("module object contains an undeclared local function body");
            continue;
        }
        const std::string name=object.symbol_name(static_cast<uint32_t>(i));
        if(symbol.section==kUndefinedSection)
            return reject("module object contains unresolved nonlocal symbol: "+name);
        if(symbol.binding!=Binding::Global||symbol.visibility!=Visibility::Default||
           symbol.type!=SymbolType::Function||!declarations.contains(name)||
           symbol.section>=object.sections.size()||
           object.sections[symbol.section].kind!=SectionKind::Text||
           !symbol.size||symbol.value>=object.sections[symbol.section].size||
           symbol.size>object.sections[symbol.section].size-symbol.value)
            return reject("module object contains unexpected or non-callable export: "+name);
        if(!definitions.emplace(name,Body{symbol.section,symbol.value,symbol.size}).second)
            return reject("module object contains duplicate definition: "+name);
    }
    if(definitions.size()!=declarations.size())
        return reject("module object does not define the exact BMI exports");
    const auto& first=definitions.begin()->second;
    const auto& second=std::next(definitions.begin())->second;
    if(first.section==second.section&&first.offset<second.offset+second.size&&
       second.offset<first.offset+first.size)
        return reject("module object exports overlapping callable bodies");
    exports=std::move(bmi.exports);records=work.records;
    return true;
}
}
