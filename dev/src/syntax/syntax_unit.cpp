#include "syntax/syntax_unit.h"
#include "syntax/module_intent_document.h"

namespace syntax {

SyntaxUnit::SyntaxUnit(const PreprocessorOptions& options,const std::string& path,bool syntax_only,NativeTuDependencyFacts* dependency_facts,
    std::istream* input,const driver::NativeCpp2SourceMap* cpp2_map)
	: preprocessor_(options,path,input,dependency_facts,cpp2_map), post_tokens_(preprocessor_, &preprocessor_.identifiers(), options.literals,
										options.target, options.gnu_c(), options.cxx_edition),
	  tokens_(post_tokens_, spellings_, options.language == SourceLanguage::C),
	  parser_(tokens_, preprocessor_.identifiers(), arena_, options.hosted, options.cxx_edition >= 14,
		  options.cxx_edition >= 17, options.language == SourceLanguage::C, syntax_only, options.cxx_edition >= 20,
		  options.cxx_edition >= 29, options.cxx_edition >= 23, options.cxx_edition >= 26),
	  tree_(nullptr)
{
	post_tokens_.defer_imaginary_values();
	post_tokens_.set_source_positions(
		preprocessor_, options.iso_c_before_c99(), options.diagnose_pre_c23_binary_literals());
	parser_.set_source_positions(preprocessor_);
	tokens_.observe_pack(preprocessor_.pack_state());
	preprocessor_.observe_visibility_pragma(&tokens_, ParseTokenStream::note_visibility_pragma);
	if (options.language == SourceLanguage::C)
	{
		post_tokens_.set_c23(options.c_edition >= CEdition::C23);
		post_tokens_.set_short_wchar(options.short_wchar);
		preprocessor_.observe_c_float_pragma(&tokens_, ParseTokenStream::note_c_float_pragma);
		parser_.set_c_contract_default(options.c_contract_by_default);
		parser_.set_c_edition(options.c_edition);
	}
	tokens_.set_prelude(preprocessor_.builtin_begin(), preprocessor_.builtin_end());
}

bool SyntaxUnit::parse()
{
	try
	{
		tree_ = parser_.parse_translation_unit();
		if (tree_ == nullptr) {
            preprocessor_.note_diagnostic(parser_.error_location(),"parse","error","syntax error");
			error_ = preprocessor_.describe(parser_.error_location(), "syntax error");
        }
	}
	catch (const UnsupportedNativeModule& e)
	{
		unsupported_module_ = e.syntax();
		has_unsupported_module_ = true;
        preprocessor_.note_diagnostic(e.location(),"parse","error",e.what());
		error_ = preprocessor_.describe(e.location(), e.what());
	}
	catch (const ParseError& e)
	{
        preprocessor_.note_diagnostic(e.location(),"parse","error",e.what());
		error_ = preprocessor_.describe(e.location(), e.what());
	}
	catch (const PreprocessError& e)
	{
        preprocessor_.note_diagnostic(e.location(),"preprocess","error",e.what());
		error_ = preprocessor_.describe(e);
	}
	catch (const SourceError& e)
	{
        preprocessor_.note_diagnostic(preprocessor_.source_error_location(e),"lex","error",e.what());
		error_ = preprocessor_.describe(e);
	}
	catch (const InternalError& e)
	{
		throw locate(e);
	}
	return tree_ != nullptr;
}

bool SyntaxUnit::inspect_module_source(ModuleIntentDocument& document, bool scan, bool provider)
{
    document = {};
    try
    {
        if (parser_.parse_module_intent_document(document, scan, provider)) return true;
        preprocessor_.note_diagnostic(parser_.error_location(),"parse","error","unsupported or invalid module inspection syntax");
        error_ = preprocessor_.describe(parser_.error_location(), "unsupported or invalid module inspection syntax");
    }
    catch (const ParseError& e) { preprocessor_.note_diagnostic(e.location(),"parse","error",e.what()); error_ = preprocessor_.describe(e.location(), e.what()); }
    catch (const PreprocessError& e) { preprocessor_.note_diagnostic(e.location(),"preprocess","error",e.what()); error_ = preprocessor_.describe(e); }
    catch (const SourceError& e) { preprocessor_.note_diagnostic(preprocessor_.source_error_location(e),"lex","error",e.what()); error_ = preprocessor_.describe(e); }
    catch (const InternalError& e) { throw locate(e); }
    document = {};
    return false;
}

bool SyntaxUnit::parse_module_provider(ModuleIntentDocument& document,const std::string& name,bool allow_imports)
{
    if(!inspect_module_source(document,false,!allow_imports)) return false;
    const auto fail=[&](uint32_t at,const char* message){
        preprocessor_.note_diagnostic(at,"parse","error",message);
        error_=preprocessor_.describe(at,message); return false;
    };
    if(document.introducer.kind!="module-interface"||!document.introducer.exported||
        document.introducer.name!=name)
        return fail(document.introducer.location,"native module provider name or primary interface does not match");
    if(!document.imports.empty()&&!allow_imports)
        return fail(document.imports.front().location,"native module provider does not support imports (S18)");
    if(allow_imports) {
        bool declarations=false;
        for(const auto& entry:document.order) {
            if(!entry.import){declarations=true;continue;}
            const auto& i=document.imports.at(entry.index);
            if(declarations||i.kind!="module-import"||i.exported||!i.complete_introducer||
               i.fragment!=WrittenModuleFragment::Purview||!i.attributes.empty())
                return fail(i.location,"Strict module provider chain supports only ordinary named import prefix declarations");
        }
    }
    if(document.has_global_fragment||!document.introducer.attributes.empty())
        return fail(document.introducer.location,"unsupported native module provider global fragment or attributes");
    if(!dependency_headers(true).empty())
        return fail(document.introducer.location,"native module provider does not support included declarations");
    std::vector<Decl*> declarations;
    declarations.reserve(document.declarations.size());
    for(const auto& entry:document.declarations) {
        if(!entry.declaration) return fail(document.introducer.location,"invalid native module declaration identity");
        declarations.push_back(const_cast<Decl*>(entry.declaration));
    }
    tree_=arena_.allocate_array<TranslationUnit>(1);
    tree_->declarations={arena_.copy_array(declarations.data(),declarations.size()),
                         static_cast<uint32_t>(declarations.size())};
    return true;
}

bool SyntaxUnit::parse_module_importer(ModuleIntentDocument& document)
{
    if(!inspect_module_source(document,false))return false;
    const auto fail=[&](uint32_t at,const char* message){
        preprocessor_.note_diagnostic(at,"parse","error",message);
        error_=preprocessor_.describe(at,message);return false;
    };
    if(!document.introducer.name.empty()||document.has_global_fragment||document.has_private_fragment)
        return fail(document.introducer.location,"native module importer requires an ordinary translation unit");
    if(document.imports.empty())return fail(0,"native module importer requires explicit source import declarations");
    if(!dependency_headers(true).empty())
        return fail(document.imports.front().location,"native module importer does not support included declarations");
    bool declarations=false;
    for(const auto& entry:document.order) {
        if(!entry.import){declarations=true;continue;}
        const auto& i=document.imports[entry.index];
        if(declarations||i.kind!="module-import"||i.exported||!i.complete_introducer||
           i.fragment!=WrittenModuleFragment::Purview||!i.attributes.empty())
            return fail(i.location,"native module importer supports only ordinary named import prefix declarations");
    }
    std::vector<Decl*> parsed;
    for(const auto& entry:document.declarations) {
        if(!entry.declaration||entry.form!=WrittenExportForm::None)
            return fail(document.imports.front().location,"invalid native module importer declaration origin");
        parsed.push_back(const_cast<Decl*>(entry.declaration));
    }
    tree_=arena_.allocate_array<TranslationUnit>(1);
    tree_->declarations={arena_.copy_array(parsed.data(),parsed.size()),static_cast<uint32_t>(parsed.size())};
    return true;
}

InternalError SyntaxUnit::locate(const InternalError& error) const
{
	if (!error.has_location())
		return error;
	return InternalError(preprocessor_.describe(error.location(), error.what()));
}

} // namespace syntax
