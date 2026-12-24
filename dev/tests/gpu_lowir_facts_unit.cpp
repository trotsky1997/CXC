#include "gpu_compile/lowir_facts.hpp"
#include "lowir/builder.h"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <sstream>
using namespace cxc::gpu_compile;
namespace {
#define require(...) do { if(!static_cast<bool>((__VA_ARGS__))) { std::fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#__VA_ARGS__); std::abort(); } } while(false)
lowir::NameId name(lowir::Program& p,const char* value) { return p.names.intern(value,static_cast<uint32_t>(std::strlen(value))); }
lowir::SymbolId function(lowir::Program& p,const char* spelling,lowir::TypeKind parameter=lowir::TypeKind::Void) {
    lowir::Signature signature{}; signature.first_parameter=p.parameters.size(); signature.result=lowir::Type::scalar(lowir::TypeKind::I32);
    if(parameter!=lowir::TypeKind::Void) {
        lowir::Parameter value{}; value.name=name(p,"input"); value.type=lowir::Type::scalar(parameter); p.parameters.push_back(value); signature.parameter_count=1;
    }
    const auto id=p.symbol_for(name(p,spelling)); p.declare_function(id,lowir::SymbolKind::FunctionDefinition,p.add_signature(signature)); return id;
}
}
int main() {
    {
        lowir::Program p; const auto id=function(p,"paths",lowir::TypeKind::I1); lowir::FunctionBuilder b(p,id);
        const auto entry=b.add_block(name(p,"entry")), yes=b.add_block(name(p,"yes")), no=b.add_block(name(p,"no")), dead=b.add_block(name(p,"dead"));
        b.place_block(entry); b.place_block(yes); b.place_block(no); b.place_block(dead);
        const auto src=name(p,"paths.cpp");
        b.set_insertion_block(entry); b.set_current_location(lowir::DebugLocation{src,2,1,0});
        b.branch(lowir::Value::temp(0),yes,no);
        b.set_insertion_block(yes); b.set_current_location(lowir::DebugLocation{src,3,2,0});
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32),b.integer(5));
        b.set_insertion_block(no); b.set_current_location(lowir::DebugLocation{src,4,2,0});
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32),b.integer(6));
        b.set_insertion_block(dead); b.set_current_location(lowir::DebugLocation{src,6,5,0});
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32),b.integer(7)); b.finish();
        const auto facts=analyze_lowir_facts(p,Device::cpu,8);
        if(!facts.ok || !facts.complete) {
            const auto& f=facts.functions.front();
            const auto show=[](const char* name,const FactStage& stage){
                if(stage.state==FactState::error || stage.state==FactState::unsupported)
                    std::fprintf(stderr,"%s: %s\n",name,stage.message.c_str());
            };
            show("CFG",f.cfg_stage);show("use-def",f.use_def_stage);show("fold",f.fold_stage);
            show("dominance",f.dominance_stage);show("init",f.init_stage);show("liveness",f.liveness_stage);
            show("pointer",f.pointer_origin_stage);show("constprop",f.constprop_stage);show("loop",f.loop_stage);
            show("phi",f.phi_stage);show("postdominance",f.postdominance_stage);show("control",f.control_dependence_stage);
            show("reaching defs",f.reaching_definition_stage);show("interval",f.interval_stage);show("nullness",f.nullness_stage);
            std::fprintf(stderr,"ok %d complete %d stack unsupported %zu\n",facts.ok,facts.complete,f.stack_lifetime.unsupported.size());
        }
        require(facts.ok && facts.complete && facts.functions.size()==1);
        const auto& f=facts.functions[0]; require(f.symbol==id && f.cfg_stage.state==FactState::computed);
        require((f.cfg.block_ids==std::vector<uint32_t>{entry,yes,no,dead}));
        require((f.reachability.reachable==std::vector<uint8_t>{1,1,1,0}));
        require(f.unreachable_source.size()==1);
        require(f.unreachable_source.front().block==dead && f.unreachable_source.front().source_file=="paths.cpp");
        require(f.unreachable_source.front().location.line==6 && f.unreachable_source.front().location.column==5);
        std::ostringstream emitted; require(write_lowir_facts_json(emitted,facts,"paths.cpp"));
        require(emitted.str().find("\"unreachableSource\"")!=std::string::npos);
        require(f.reachability.rounds==2 && f.use_def_input.parameter_ids==std::vector<lowir::TempId>{0});
        require(f.use_def.uses.size()==1 && f.use_def.uses[0].value_id==0 && f.use_def.uses[0].defining_instruction_id==use_def_unresolved);
        require(f.fold_stage.state==FactState::empty && !f.fold_stage.attempted);
        const auto limited=analyze_lowir_facts(p,Device::cpu,1); require(!limited.ok && !limited.complete);
        const auto automatic=analyze_lowir_facts(p,Device::automatic,8); require(automatic.ok);
        if(!gpu_backend_built()) require(automatic.functions[0].cfg_stage.fallback && automatic.functions[0].use_def_stage.fallback);
    }
    {
        lowir::Program p; const auto id=function(p,"literal_ops"); lowir::FunctionBuilder b(p,id);
        const auto entry=b.add_block(name(p,"entry")); b.place_block(entry); b.set_insertion_block(entry);
        const auto sum=b.binary(lowir::BinaryOp::Add,lowir::Type::scalar(lowir::TypeKind::I32),b.integer(17),b.integer(25),name(p,"sum"));
        b.binary(lowir::BinaryOp::Div,lowir::Type::scalar(lowir::TypeKind::I32),b.integer(1),b.integer(0),name(p,"invalid"));
        b.binary(lowir::BinaryOp::UDiv,lowir::Type::scalar(lowir::TypeKind::I64),b.integer(84),b.integer(2),name(p,"wide"));
        b.binary(lowir::BinaryOp::Add,lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(sum),b.integer(1),name(p,"not-literal"));
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32),lowir::Value::temp(sum)); b.finish();
        const auto facts=analyze_lowir_facts(p,Device::cpu);
        require(facts.ok && !facts.complete && facts.functions[0].fold.values.size()==3);
        const auto& values=facts.functions[0].fold.values;
        require(values[0].value && *values[0].value==42 && values[0].status==FoldStatus::folded);
        require(!values[1].value && values[1].status==FoldStatus::invalid);
        require(values[2].value && *values[2].value==42);
        require(facts.functions[0].skipped_folds.size()==1);
        require(p.functions[p.symbols[id].detail].body->instructions[0].op==lowir::Opcode::Binary);
        std::ostringstream json; require(write_lowir_facts_json(json,facts,"fixture.lowir"));
        require(json.str().find("\"optimizationChanged\":false")!=std::string::npos);
        require(json.str().find("\"signedness\":\"neutral\"")!=std::string::npos);
    }
    {
        lowir::Program p; const auto id=function(p,"indirect"); lowir::FunctionBuilder b(p,id);
        const auto entry=b.add_block(name(p,"entry")); b.place_block(entry); b.set_insertion_block(entry);
        b.append(lowir::make_instruction(lowir::Opcode::IndirectJump,lowir::Type::scalar(lowir::TypeKind::Void))); b.finish();
        const auto facts=analyze_lowir_facts(p,Device::cpu);
        require(facts.ok && !facts.complete && facts.functions[0].cfg_stage.state==FactState::unsupported);
        require(facts.functions[0].cfg_stage.message.find("indirect jump")!=std::string::npos);
    }
    if(!gpu_backend_built()) {
        lowir::Program p; const auto id=function(p,"gpu_unavailable"); lowir::FunctionBuilder b(p,id);
        const auto entry=b.add_block(name(p,"entry")); b.place_block(entry); b.set_insertion_block(entry);
        b.ret(lowir::Type::scalar(lowir::TypeKind::I32),b.integer(1)); b.finish();
        const auto facts=analyze_lowir_facts(p,Device::gpu);
        require(!facts.ok && facts.functions[0].cfg_stage.state==FactState::error);
        require(facts.functions[0].cfg_stage.attempted && !facts.functions[0].cfg_stage.completed);
    }
}
