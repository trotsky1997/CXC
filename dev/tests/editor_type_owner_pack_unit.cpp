// SPDX-License-Identifier: Apache-2.0
#include "sema/editor_type_identity.h"
#include "sema/entity_records.h"

#include <cassert>

int main() {
    using namespace sema;
    ClassEntity first_entity{};
    first_entity.kind = EntityKind::Class;
    first_entity.key = TokenKind::KW_STRUCT;
    first_entity.label = "First";
    ClassEntity second_entity{};
    second_entity.kind = EntityKind::Class;
    second_entity.key = TokenKind::KW_STRUCT;
    second_entity.label = "Second";
    Type first{}, second{}, integer{};
    first.kind = second.kind = TypeKind::Class;
    first.entity = &first_entity;
    second.entity = &second_entity;
    first_entity.type = &first;
    second_entity.type = &second;
    first.target = second.target = integer.target = target_model::Target::Linux;
    integer.kind = TypeKind::Fundamental;
    integer.fundamental = FundamentalType::Int;
    assert(EditorTypeIdentityUnitTest(&first, &second, &integer));
    return 0;
}
