// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include "syntax/ast.h"
#include <cassert>
int main(){
    sema::TrivialCopyObservations o;sema::Type a{},alias{},b{},boolean{};
    a.canonical=&a;alias.canonical=&a;b.canonical=&b;boolean.canonical=&boolean;
    syntax::Expr x{},y{};int c=0,d=0;
    assert(!o.find_fold(&x)&&!o.find_base(&c));
    o.remember_fold(&x,&a,&boolean,1);assert(o.find_fold(&x)->operand==&a&&o.find_fold(&x)->bits==1);
    o.remember_fold(&x,&alias,&boolean,1);assert(o.find_fold(&x)->operand==&a);
    o.remember_fold(&y,&b,&boolean,0);assert(o.find_fold(&y)->bits==0);
    o.remember_fold(&x,&a,&boolean,0);assert(!o.find_fold(&x));
    o.remember_fold(&x,&a,&boolean,1);assert(!o.find_fold(&x)&&o.find_fold(&y));
    o.remember_base(&c,&x,&a);assert(o.find_base(&c)->expression==&x);
    o.remember_base(&c,&x,&a);assert(o.find_base(&c)->type==&a);
    o.remember_base(&d,&y,&b);assert(o.find_base(&d)->type==&b);
    o.remember_base(&c,&y,&a);assert(!o.find_base(&c));
    o.remember_base(&c,&x,&a);assert(!o.find_base(&c)&&o.find_base(&d));
}
