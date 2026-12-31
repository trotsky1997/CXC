// SPDX-License-Identifier: Apache-2.0
// Two separately lowered units, one ephemeral reference proof.
void check_parser_pair_options(const Invocation& v) {
    if(v.strict_provider.empty()&&v.strict_provider_dir.empty())return;
    if(!v.native_strict||v.strict_provider.empty()||v.strict_provider_dir.empty()||
       !v.compile_only||v.syntax_only||v.preprocess_only||v.emit_lowir||v.whole_source_lto||
       v.strict_program||v.provisional_runtime||v.ordinary_module||v.optimizer.level!=0||
       v.inputs.size()!=1||v.inputs.front().kind!=Input::Kind::Source||v.inputs.front().inferred_c||
       !std::filesystem::path(v.inputs.front().name).is_absolute()||
       !ends_with(v.inputs.front().name,".cpp")||!ends_with(v.strict_provider,".cpp")||
       v.target!=native::Target::Linux||v.preprocessor.cxx_edition!=29||
       v.preprocessor.source_lex.compile_device!=cxc::gpu_compile::Device::cpu||
       v.c_environment!=CEnvironment::Freestanding||!v.sdk_freestanding_headers||v.native_sdk.root.empty()||
       !ends_with(v.output,".obj")||v.dependencies.mode!=MakeDependencies::Mode::None||
       v.safety_report_output.empty()||v.diagnostic_facts_output.empty()||v.dependency_facts_output.empty()||
       !v.typed_facts_output.empty()||!v.ownership_facts.empty()||!v.compile_facts_output.empty()||
       !v.program_facts_output.empty()||!v.link_facts_output.empty()||!v.cpp2_facts_output.empty()||
       !v.module_batch.empty()||!v.module_batch_facts.empty()||!v.module_provider.empty()||
       !v.module_imports.empty()||!v.module_bmi.empty()||!v.module_facts.empty()||
       !v.module_import_facts.empty()||!v.module_query_facts.empty()||!v.header_batch.empty()||
       !v.recheck_private.empty()||!v.recheck_facts.empty()||!v.analysis_facts_output.empty()||
       !v.include_trace_output.empty()||v.header_stats||v.analysis_completion||v.impact_only||
       v.function_census||v.stats)
        throw InvocationError("Strict provider requires two C++29 Linux SDK inputs, -O0 -c, .obj and three reports");
}

int compile_parser_pair(Invocation& caller,Invocation provider) {
    using cxc::gpu_compile::same_compile_facts_path;
    if(same_compile_facts_path(caller.inputs.front().name,caller.strict_provider))
        throw InvocationError("Strict provider must be a distinct input");
    provider.inputs.front().name=caller.strict_provider;
    const auto base=caller.strict_provider_dir+"/";
    provider.output=base+"unit.obj";
    provider.diagnostic_facts_output=base+"diagnostics.json";
    provider.safety_report_output=base+"safety.jsonl";
    provider.dependency_facts_output=base+"dependencies.json";
    const std::vector<std::string> all={provider.output,provider.diagnostic_facts_output,
        provider.safety_report_output,provider.dependency_facts_output,caller.output,
        caller.diagnostic_facts_output,caller.safety_report_output,caller.dependency_facts_output};
    for(size_t i=0;i<all.size();++i) {
        if(all[i].empty()||all[i]=="-")throw InvocationError("Strict pair requires regular files");
        check_output(caller,all[i]);check_output(provider,all[i]);
        for(size_t j=0;j<i;++j)
            if(same_compile_facts_path(all[i],all[j]))throw InvocationError("Strict pair output alias");
    }
    StrictPairStaging first,second;
    StrictParserExport proof;
    provider.parser_export=&proof;
    if(compile_native_reports(provider,false,&first,&all)!=EXIT_SUCCESS||!proof.entry.observed())
        throw InvocationError("Strict reference provider was not proved");
    caller.parser_import=&proof;
    if(compile_native_reports(caller,false,&second,&all)!=EXIT_SUCCESS)
        throw InvocationError("Strict reference consumer was not proved");
    if(!first.inputs.headers_covered_by(second.inputs))
        throw InvocationError("Strict reference inputs differ between translation units");
    std::string error;
    for(auto* batch:{&first,&second})
        for(auto& file:batch->files)
            if(!file.publish(error))throw InvocationError(error);
    for(auto* batch:{&first,&second})
        for(auto& file:batch->files)file.commit();
    return EXIT_SUCCESS;
}
