// SPDX-License-Identifier: Apache-2.0
#include "driver/native_module_import.h"
#include "driver/native_module_batch_registry.h"
#include "syntax/module_intent_document.h"
#include <ostream>
#include <unordered_map>
#include <unordered_set>

namespace driver {
namespace {
void quote(std::ostream& o,const std::string& s){
    constexpr char hex[]="0123456789abcdef";o.put('"');
    for(unsigned char c:s){if(c=='"'||c=='\\')o.put('\\'),o.put(char(c));else if(c<32)o<<"\\u00"<<hex[c>>4]<<hex[c&15];else o.put(char(c));}
    o.put('"');
}
}
bool load_native_module_imports(const syntax::ModuleIntentDocument& doc,
    const std::vector<NativeModuleImportMapping>& mappings,uint32_t edition,
    NativeModuleImportPlan& out,uint32_t& location,std::string& error,const NativeModuleBatchRegistry* batch)
{
    out={};error.clear();location=doc.imports.empty()?0:doc.imports.front().location;
    auto fail=[&](std::string e){error=std::move(e);out={};return false;};
    if(mappings.size()>kNativeModuleImportLimit)return fail("native module importer mapping budget exceeded");
    std::unordered_map<std::string,const NativeModuleImportMapping*> available;
    for(const auto& map:mappings) {
        if(!native_module_name(map.name)||map.path.empty()||map.path=="-")return fail("invalid native module BMI mapping");
        if(!available.emplace(map.name,&map).second)return fail("duplicate native module BMI mapping");
    }
    out.edition=edition;
    out.modules.reserve(available.size());
    std::unordered_set<std::string> loaded,export_names;
    for(const auto& request:doc.imports) {
        location=request.location;++out.requests;
        auto mapped=available.find(request.name);
        if(mapped==available.end())return fail("no explicit native module BMI mapping for "+request.name);
        if(!loaded.insert(request.name).second){++out.reuses;continue;}
        NativeModuleImportLoaded entry;entry.name=request.name;entry.path=mapped->second->path;entry.location=location;
        if(out.bytes>=kNativeModuleImportBytes)return fail("native module importer BMI byte budget exceeded");
        if(batch) {
            const auto* retained=batch->find(entry.name,entry.path,edition,error);
            if(!retained){out={};return false;}
            entry.shared=&retained->bmi;entry.work=retained->work;
            ++out.batch_reuses;
        } else {
            if(!read_native_module_bmi(entry.path,entry.bmi,entry.work,error,kNativeModuleImportBytes-out.bytes)){
                out={};return false;
            }
            ++out.physical_reads;out.physical_bytes+=entry.work.bytes;out.physical_records+=entry.work.records;
        }
        const auto& metadata=entry.metadata();
        if(metadata.module!=request.name)return fail("native module BMI identity does not match import "+request.name);
        if(metadata.edition!=edition)return fail("native module BMI edition does not match importer");
        if(entry.work.bytes>kNativeModuleImportBytes-out.bytes)return fail("native module importer BMI byte budget exceeded");
        if(entry.work.records>kNativeModuleBmiRecordLimit-out.records)return fail("native module importer exported binding budget exceeded");
        // The retained batch registry has already established global unique
        // C export identities across all providers. Standalone imports still
        // validate their independently decoded selected documents.
        if(!batch)for(const auto& r:metadata.exports)
            if(!export_names.insert(r.name).second)return fail("duplicate native module imported function name: "+r.name);
        out.bytes+=entry.work.bytes;out.records+=entry.work.records;
        out.modules.push_back(std::move(entry));
    }
    if(loaded.size()!=available.size())return fail("unused explicit native module BMI mapping");
    out.specs.reserve(out.records);
    // The module vector is complete and stable before any borrowed record
    // pointer is formed. Each decoded actual record has exactly one spec.
    for(const auto& module:out.modules)for(const auto& r:module.metadata().exports)
        out.specs.push_back({&r,module.location});
    return !out.specs.empty();
}
void write_native_module_import_facts(std::ostream& o,const NativeModuleImportPlan& p,
    const std::string& source,const std::string& object,uint64_t object_bytes)
{
    o<<"{\"schema\":\"cxc.native-module-importer.v1\",\"scope\":\"native-module-importer-v1\",\"accepted\":true,"
       "\"target\":\"linux-x64\",\"safety\":\"ordinary-native\",\"bodySafety\":\"unproved\","
       "\"validatedBmis\":true,\"validatedObject\":true,\"cxxEdition\":"<<p.edition<<",\"source\":";quote(o,source);
    o<<",\"object\":";quote(o,object);o<<",\"objectBytes\":"<<object_bytes<<",\"importRequests\":"<<p.requests
      <<",\"modulesLoaded\":"<<p.modules.size()<<",\"moduleReuses\":"<<p.reuses<<",\"bmiBytes\":"<<p.bytes
      <<",\"bmiRecordsRead\":"<<p.physical_records<<",\"bmiReads\":"<<p.physical_reads
      <<",\"bmiBytesRead\":"<<p.physical_bytes<<",\"bmiRecordsBound\":"<<p.records
      <<",\"batchBmiReuses\":"<<p.batch_reuses<<",\"importedFunctions\":"<<p.specs.size()
      <<",\"typedBindings\":"<<p.semantic.typed_bindings<<",\"importedCalls\":"<<p.semantic.imported_calls
      <<",\"typedSignatureChecks\":"<<p.semantic.typed_signature_checks
      <<",\"visibleBindingChecks\":"<<p.semantic.visible_binding_checks
      <<",\"loweredImportSymbols\":"<<p.lowered_symbols.size()<<",\"modules\":[";
    bool first=true;for(const auto& m:p.modules){if(!first)o<<',';first=false;o<<"{\"name\":";quote(o,m.name);
        o<<",\"bmi\":";quote(o,m.path);o<<",\"cxxEdition\":"<<m.metadata().edition<<",\"exportedFunctions\":"<<m.metadata().exports.size()
          <<",\"bmiBytes\":"<<m.work.bytes<<'}';}
    o<<"],\"importedSymbols\":[";
    first=true;for(const auto& name:p.semantic.imported_symbols){if(!first)o<<',';first=false;quote(o,name);}
    o<<"]}\n";
}
}
