// SPDX-License-Identifier: Apache-2.0
#include "owner.hpp"
#include <utility>
void checked(Result&);
int main() {
    auto ok=names(2);
    checked(ok);
    if(&ok.value()!=&*ok)return 1;
    auto moved=std::move(ok).value();
    if(moved.size()!=2||!ok->empty())return 2;
    auto failed=names(-8);
    try {checked(failed);return 3;}catch(std::bad_expected_access<Issue>& ex){
        if(!ex.what()[0]||ex.error().context.size()!=2||ex.error().context[0]!=-8)return 4;
        ex.error().context[0]=7;
    }
    if(failed.error().context[0]!=-8)return 5;
    const auto frozen=names(-4);
    try{frozen.value();return 6;}catch(const std::bad_expected_access<void>& ex){if(!ex.what())return 7;}
    try{std::move(failed).value();return 8;}catch(const std::bad_expected_access<Issue>& ex){
        if(ex.error().context[0]!=-8||!failed.error().context.empty())return 9;
    }
    validate(0).value();
    try{validate(-2).value();return 10;}catch(const std::bad_expected_access<Issue>& ex){
        if(ex.error().context[0]!=-2)return 11;
    }
    return 42;
}
