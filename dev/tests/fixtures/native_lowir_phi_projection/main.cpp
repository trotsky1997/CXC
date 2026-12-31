// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_phi_parallel_copy.hpp"
using namespace cxc::gpu_compile;
using lowir::Value;
using lowir::ValueKind;
static bool transfer(const PhiCopy& c,lowir::TempId destination,std::size_t index) {
    return c.kind==PhiCopyKind::Transfer && c.destination==destination && c.transfer_index==index;
}
int main() {
    CriticalEdgeResult original;
    CriticalEdgeWork swap;
    swap.predecessor=6;swap.successor=3;swap.critical=true;
    swap.transfers.push_back(PhiTransfer{1,Value::temp(2)});
    swap.transfers.push_back(PhiTransfer{2,Value::temp(1)});
    original.edges.push_back(swap);
    CriticalEdgeWork mixed;
    mixed.predecessor=8;mixed.successor=4;
    mixed.transfers.push_back(PhiTransfer{7,Value::make(ValueKind::Integer,7)});
    mixed.transfers.push_back(PhiTransfer{6,Value::temp(7)});
    mixed.transfers.push_back(PhiTransfer{8,Value::slot(8)});
    mixed.transfers.push_back(PhiTransfer{9,Value::temp(9)});
    original.edges.push_back(mixed);
    CriticalEdgeWork chain;
    chain.predecessor=1;chain.successor=5;
    chain.transfers.push_back(PhiTransfer{12,Value::temp(13)});
    chain.transfers.push_back(PhiTransfer{13,Value::temp(14)});
    original.edges.push_back(chain);
    CriticalEdgeWork empty;
    empty.predecessor=2;empty.successor=5;
    original.edges.push_back(empty);
    const auto result=plan_phi_parallel_copies(original);
    if(!result||result.edges.size()!=4)return 1;
    const auto& first=result.edges[0];const auto& a=first.plan;
    if(first.predecessor!=6||first.successor!=3||!first.critical||!a||a.scratch_count!=1||a.copies.size()!=3)return 2;
    if(a.copies[0].kind!=PhiCopyKind::SaveTemporary||a.copies[0].source_temporary!=1||a.copies[0].scratch!=0||
       !transfer(a.copies[1],1,0)||a.copies[2].kind!=PhiCopyKind::FromScratch||a.copies[2].destination!=2||a.copies[2].scratch!=0)return 3;
    const auto& second=result.edges[1];const auto& b=second.plan;
    if(second.predecessor!=8||second.successor!=4||second.critical||!b||b.scratch_count||b.copies.size()!=3)return 4;
    if(!transfer(b.copies[0],6,1)||!transfer(b.copies[1],7,0)||!transfer(b.copies[2],8,2))return 5;
    if(!original.edges[1].transfers[0].source.is(ValueKind::Integer)||original.edges[1].transfers[0].source.index!=7||
       !original.edges[1].transfers[2].source.is(ValueKind::Slot)||original.edges[1].transfers[2].source.index!=8)return 6;
    const auto& third=result.edges[2];const auto& c=third.plan;
    if(third.predecessor!=1||third.successor!=5||!c||c.scratch_count||c.copies.size()!=2||
       !transfer(c.copies[0],12,0)||!transfer(c.copies[1],13,1))return 7;
    if(!result.edges[3].plan||!result.edges[3].plan.copies.empty()||result.edges[3].plan.scratch_count)return 8;
    CriticalEdgeResult invalid;
    invalid.error=CriticalEdgeError::InvalidCfg;invalid.diagnostic="actual invalid CFG";
    const auto invalid_plan=plan_phi_parallel_copies(invalid);
    if(invalid_plan||invalid_plan.error!=PhiCopyError::InvalidCriticalEdges||invalid_plan.diagnostic!="actual invalid CFG"||!invalid_plan.edges.empty())return 9;
    CriticalEdgeWork duplicate;
    duplicate.transfers.push_back(PhiTransfer{2,Value::temp(2)});
    duplicate.transfers.push_back(PhiTransfer{2,Value::make(ValueKind::Integer,0)});
    original.edges.push_back(duplicate);
    const auto duplicate_plan=plan_phi_parallel_copies(original);
    if(duplicate_plan||duplicate_plan.error!=PhiCopyError::DuplicateDestination||!duplicate_plan.edges.empty()||
       duplicate_plan.diagnostic!="Parallel copies contain a duplicate destination")return 10;
    CriticalEdgeResult none;
    const auto empty_plan=plan_phi_parallel_copies(none);
    if(!empty_plan||!empty_plan.edges.empty())return 11;
    return 42;
}
