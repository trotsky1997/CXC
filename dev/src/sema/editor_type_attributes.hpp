#pragma once

#include <cstdint>
#include <string>

#include "sema/semantic_types.h"

namespace sema {

inline std::string editor_type_attributes_json(const Type& type)
{
    std::string json = "{";
    auto field = [&](const char* name, const std::string& value) {
        if (json.size() != 1)
            json += ',';
        json += '"';
        json += name;
        json += "\":";
        json += value;
    };
    auto number = [&](const char* name, uint64_t value) {
        field(name, std::to_string(value));
    };
    auto boolean = [&](const char* name, bool value) {
        field(name, value ? "true" : "false");
    };
    auto label = [&](const char* name, const char* value) {
        field(name, std::string("\"") + value + '"');
    };

    number("target", static_cast<uint64_t>(type.target));
    boolean("variablyModified", type.c_variably_modified);
    boolean("runtimeSized", type.c_runtime_size);

    if (type.kind == TypeKind::Fundamental || type.kind == TypeKind::BitInt ||
        type.kind == TypeKind::Mode)
        number("fundamentalKind", static_cast<uint64_t>(type.fundamental));

    if (type.kind == TypeKind::Array) {
        if (type.runtime_array()) {
            label("arrayBoundKind", "runtime");
        } else if (type.c_array_star()) {
            label("arrayBoundKind", "star");
        } else if (type.zero_length_array()) {
            label("arrayBoundKind", "zero");
            number("arrayBound", 0);
        } else if (type.owner) {
            label("arrayBoundKind", "dependent");
        } else if (type.bound != 0) {
            label("arrayBoundKind", "known");
            number("arrayBound", type.bound);
        } else {
            label("arrayBoundKind", "unknown");
        }
    } else if (type.kind == TypeKind::Vector) {
        if (type.owner) {
            label("vectorBoundKind", "dependent");
        } else if (type.bound != 0) {
            label("vectorBoundKind", "known");
            number("vectorBound", type.bound);
        } else {
            label("vectorBoundKind", "unknown");
        }
        boolean("extendedVector", type.function_cv != 0);
    } else if (type.kind == TypeKind::Function) {
        number("functionCv", type.function_cv);
        if (type.is_nothrow_function()) {
            label("noexceptKind", "nonthrowing");
        } else if (!type.owner ||
                   (type.owner->kind == TypeKind::Value && type.owner->bound == 0)) {
            label("noexceptKind", "potentially-throwing");
        } else {
            label("noexceptKind", "dependent");
        }
        boolean("unprototyped", type.c_unprototyped());
        boolean("variadic", type.variadic);
    }

    json += '}';
    return json;
}

} // namespace sema
