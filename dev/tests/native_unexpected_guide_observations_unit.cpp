// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include "sema/function_records.h"
#include "syntax/ast.h"
#include <cassert>
int main(){
    sema::UnexpectedGuideObservations obs;
    sema::ClassEntity owner{},other{};
    sema::FunctionEntity declared{},selected{},different{};
    syntax::DeductionGuideDecl guide{},different_guide{};
    syntax::Expr arg{},other_arg{};
    sema::Type result{},alias{};result.canonical=&result;alias.canonical=&result;
    assert(!obs.declaration(&declared)&&!obs.selection(&arg));
    obs.remember_selected(&owner,&declared,&selected,&arg,&result,5);assert(!obs.selection(&arg));
    obs.remember_written(&owner,&declared,&guide);assert(obs.declaration_count()==1);
    obs.remember_selected(&owner,&declared,&selected,&arg,&result,5);assert(obs.selection_count()==1);
    obs.remember_selected(&owner,&declared,&selected,&arg,&alias,5);assert(obs.selection(&arg)->result==&result);
    obs.remember_selected(&owner,&declared,&different,&arg,&result,5);assert(!obs.selection(&arg));
    obs.remember_selected(&owner,&declared,&selected,&arg,&result,5);assert(!obs.selection(&arg));
    obs.remember_selected(&other,&declared,&selected,&other_arg,&result,6);assert(!obs.selection(&other_arg));
    obs.remember_written(&owner,&declared,&different_guide);assert(!obs.declaration(&declared));
    obs.remember_written(&owner,&declared,&guide);assert(!obs.declaration(&declared));
}
