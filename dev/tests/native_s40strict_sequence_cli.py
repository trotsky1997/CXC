#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a dormant size-bounded integer pack and its dependent substitutions."""

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_record_forms_cli import MAIN, check_inert

SOURCE = """#include <cx/utility_core.hpp>
#include <cstddef>
namespace app {
using size_t=std::size_t;
template<class T,T... I> struct number_list {
    static_assert(cx::rt::is_same<T,char>::value||cx::rt::is_same<T,signed char>::value||
        cx::rt::is_same<T,unsigned char>::value||cx::rt::is_same<T,short>::value||
        cx::rt::is_same<T,unsigned short>::value||cx::rt::is_same<T,int>::value||
        cx::rt::is_same<T,unsigned int>::value||cx::rt::is_same<T,long>::value||
        cx::rt::is_same<T,unsigned long>::value||cx::rt::is_same<T,long long>::value||
        cx::rt::is_same<T,unsigned long long>::value,"selected sequence needs supported integral type");
    using value_type=T;
    static constexpr size_t size() noexcept{return sizeof...(I);}
};
template<size_t... I> using index_list=number_list<size_t,I...>;
namespace helpers {
template<class T,T N,bool Done,T... I> struct expand;
template<class T,T N,T... I> struct expand<T,N,true,I...>{
    using type=number_list<T,I...>;
};
template<class T,T N,T... I> struct expand<T,N,false,I...>{
    using type=typename expand<T,N-1,(N==1),N-1,I...>::type;
};
template<class T,T N,bool Valid> struct checked;
template<class T,T N> struct checked<T,N,true>{
    using type=typename expand<T,N,(N==0)>::type;
};
template<class T,T N> struct checked<T,N,false>{
    static_assert(N>=0&&N<=128,"selected integer sequence extent exceeds 128");
};
}
template<class T,T N> using make_number_list=typename helpers::checked<T,N,(N>=0&&N<=128)>::type;
template<size_t N> using make_index_list=make_number_list<size_t,N>;
template<class... T> using index_list_for=make_index_list<sizeof...(T)>;
}
"""


def mutations():
    yield "double-rank", "is_same<T,char>", "is_same<T,int>"
    yield "bool", "is_same<T,short>", "is_same<T,bool>"
    yield "const", "value_type=T", "value_type=const T"
    yield "size-runtime", "constexpr size_t size", "size_t size"
    yield "size-side", "return sizeof...", "return 1+sizeof..."
    yield "throwing", " noexcept", ""
    yield "new-list", "number_list<size_t,I...>", "number_list<int,I...>"
    yield "append", "number_list<T,I...>", "number_list<T,I...,0>"
    yield "recurse", "N-1,(N==1)", "N+1,(N==1)"
    yield "selector", "N==1", "N==0"
    yield "argument", "(N==1),N-1", "(N==1),N+1"
    yield "append-first", "(N==1),N-1,I...", "(N==1),I...,N-1"
    yield "zero", "N==0", "N==1"
    yield "wrong-seed", "expand<T,N,(N", "expand<T,0,(N"
    yield "wrong-test", "N<=128,", "N<=127,"
    yield "wrong-bound", "N<=128)", "N<=129)"
    yield "wrong-sign", ",(N>=0", ",(N>0"
    yield "wrong-offset", "checked<T,N,(N", "checked<T,N+1,(N"
    yield "wrong-substitution", "make_number_list<size_t,N>", "make_number_list<int,N>"
    yield "pending", "sizeof...(T)>", "sizeof...(T)+1>"
    yield "tail", SOURCE.splitlines()[-2], ""


def demands():
    yield "extra-dependent", "template<class U,U... I> void take(app::number_list<U,I...>*);"
    yield "alias-request", "template<class U,U N> void take(app::make_number_list<U,N>*);"
    yield "identical-key", "template<class T,T N,T... V> void take(app::number_list<T,V...>*);"
    yield "concrete", "int accept(app::number_list<int,1,2>*);"
    yield "generated", "int accept(app::make_number_list<int,2>*);"
    yield "from-pack", "int accept(app::index_list_for<int,char>*);"
    yield "explicit", "template struct app::number_list<int,0>;"
    yield "extern", "extern template struct app::number_list<int,0>;"
    yield "size-member", "int count(){return app::number_list<int,0>::size();}"
    yield "size-address", "int accept(decltype(&app::number_list<int,1>::size));"


def main():
    check = StrictCheck(__doc__)
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    check_inert(check, "list", SOURCE + MAIN, machine)
    seen = 0
    for label, old, new in mutations():
        require(SOURCE.count(old) == 1, label)
        source = check.work / f"{label}.cpp"
        source.write_text(SOURCE.replace(old, new) + MAIN)
        check.run(label + "-ordinary", [*check.base, "-c", source, "-o", check.work / f"{label}.ordinary.o"], 0)
        check.compile_source(label, source, "template parameter outside")
        seen += 1
    for label, use in demands():
        check.compile_source(label, SOURCE + use + MAIN, "declaration-only bounded integer sequence")
        seen += 1
    print("Strict bounded integer pack checked with", seen, "refusals")


if __name__ == "__main__":
    main()
