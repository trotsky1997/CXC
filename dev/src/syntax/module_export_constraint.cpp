// SPDX-License-Identifier: Apache-2.0
#include "syntax/module_export_constraint.h"

namespace syntax {
namespace {
bool unqualified_identifier(const Declarator* decl) {
    const auto* name=NameOfDeclarator(decl);
    return name && name->components.size==1 && !name->qualified() &&
        name->last().kind==NameComponentKind::Identifier && !name->last().has_arguments;
}
const DeclSpecifier* static_specifier(Slice<DeclSpecifier> specs) {
    for (uint32_t i=0;i<specs.size;++i) {
        const auto& spec=specs[i];
        if (spec.kind==DeclSpecKind::Keyword && spec.keyword==TokenKind::KW_STATIC)
            return &spec;
    }
    return nullptr;
}
}
ModuleExportConstraintResult check_written_module_export(
    const ModuleDeclarationOrigins& origins,const Decl* declaration) {
    const auto* origin=origins.find(declaration);
    if (!origin) return {};
    const ModuleExportConstraintResult unresolved{
        ModuleExportConstraint::RequiresSemanticResolution,declaration->location};
    if (origin->written_export==WrittenExportForm::None) return unresolved;
    if (declaration->kind==DeclKind::Namespace) {
        const auto* ns=static_cast<const NamespaceDecl*>(declaration);
        if (!ns->name) return {ModuleExportConstraint::RejectExplicitUnnamedNamespace, ns->location};
    } else if (declaration->kind==DeclKind::Function) {
        const auto* fn=static_cast<const FunctionDecl*>(declaration);
        if (unqualified_identifier(fn->declarator))
            if (const auto* spec=static_specifier(fn->specifiers))
                return {ModuleExportConstraint::RejectExplicitStaticName,spec->location};
    } else if (declaration->kind==DeclKind::Simple) {
        const auto* simple=static_cast<const SimpleDecl*>(declaration);
        if (simple->decomposition) return unresolved;
        if (const auto* spec=static_specifier(simple->specifiers))
            for (uint32_t i=0;i<simple->declarators.size;++i)
                if (unqualified_identifier(simple->declarators[i].declarator))
                    return {ModuleExportConstraint::RejectExplicitStaticName,spec->location};
    }
    return unresolved;
}
}
