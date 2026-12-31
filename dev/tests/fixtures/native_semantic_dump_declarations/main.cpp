// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_dump.h"
#include "sema/semantics_dump.h"
#include "sema/editor_facts_dump.h"
#include <type_traits>

using TypesDump=bool(*)(const sema::SemanticGraph&,cxc::support::DumpOutput&);
using SemanticsDump=bool(*)(const syntax::TranslationUnit&,const sema::SemanticGraph&,cxc::support::DumpOutput&);
using EditorDump=void(*)(const syntax::TranslationUnit&,const SourcePositions&,const std::string&,std::ostream&,const sema::SemanticGraph*,const std::string&,const SourceLexicalUsage*);
static_assert(std::is_same<decltype(&sema::PrintTypesDump),TypesDump>::value);
static_assert(std::is_same<decltype(&sema::PrintSemanticsDump),SemanticsDump>::value);
static_assert(std::is_same<decltype(&sema::PrintEditorFacts),EditorDump>::value);
static_assert(std::is_same<decltype(&sema::AppendTypeSpelling),void(*)(const sema::Type*,std::string&)>::value);
static_assert(std::is_same<decltype(&sema::AppendWideEnumeratorValue),void(*)(const sema::WideEnumeratorEntity&,std::string&)>::value);
static_assert(std::is_same<decltype(&sema::editor_dump_detail::WriteString),void(*)(std::ostream&,const std::string&)>::value);
static_assert(std::is_same<decltype(&sema::editor_dump_detail::ExpectedType),const sema::Type*(*)(const sema::ExprFacts&)>::value);
