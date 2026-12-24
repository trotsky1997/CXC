#include "sema/editor_type_attributes.hpp"

#include <cstdint>
#include <limits>
#include <string>

namespace sema {

bool EditorTypeAttributesUnitTest()
{
    auto has = [](const std::string& json, const char* field) {
        return json.find(field) != std::string::npos;
    };
    auto lacks = [](const std::string& json, const char* field) {
        return json.find(field) == std::string::npos;
    };

    Type fundamental{};
    fundamental.kind = TypeKind::Fundamental;
    std::string json = editor_type_attributes_json(fundamental);
    if (!has(json, "\"target\":0") || !has(json, "\"variablyModified\":false") ||
        !has(json, "\"runtimeSized\":false") ||
        !has(json, (std::string("\"fundamentalKind\":") + std::to_string(static_cast<uint64_t>(fundamental.fundamental))).c_str()))
        return false;

    Type array{};
    array.kind = TypeKind::Array;
    array.element = &fundamental;
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"unknown\"") || !lacks(json, "\"arrayBound\":"))
        return false;

    array.bound = std::numeric_limits<uint64_t>::max();
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"known\"") ||
        !has(json, "\"arrayBound\":18446744073709551615"))
        return false;

    array.bound = 0;
    array.function_cv = 1;
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"zero\"") || !has(json, "\"arrayBound\":0"))
        return false;

    array.function_cv = 2;
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"star\"") || !lacks(json, "\"arrayBound\":"))
        return false;

    array.function_cv = 0;
    Type dependent{};
    dependent.kind = TypeKind::TemplateParameter;
    array.owner = &dependent;
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"dependent\"") || !lacks(json, "\"arrayBound\":"))
        return false;

    array.owner = nullptr;
    array.c_variably_modified = 1;
    array.c_runtime_size = 1;
    json = editor_type_attributes_json(array);
    if (!has(json, "\"arrayBoundKind\":\"runtime\"") || !lacks(json, "\"arrayBound\":") ||
        !has(json, "\"variablyModified\":true") || !has(json, "\"runtimeSized\":true"))
        return false;

    Type vector{};
    vector.kind = TypeKind::Vector;
    vector.element = &fundamental;
    json = editor_type_attributes_json(vector);
    if (!has(json, "\"vectorBoundKind\":\"unknown\"") || !lacks(json, "\"vectorBound\":") ||
        !has(json, "\"extendedVector\":false"))
        return false;
    vector.bound = 8;
    vector.function_cv = 1;
    json = editor_type_attributes_json(vector);
    if (!has(json, "\"vectorBoundKind\":\"known\"") || !has(json, "\"vectorBound\":8") ||
        !has(json, "\"extendedVector\":true"))
        return false;
    vector.owner = &dependent;
    json = editor_type_attributes_json(vector);
    if (!has(json, "\"vectorBoundKind\":\"dependent\"") || !lacks(json, "\"vectorBound\":"))
        return false;

    Type function{};
    function.kind = TypeKind::Function;
    function.element = &fundamental;
    function.function_cv = kConst | kVolatile;
    function.variadic = true;
    json = editor_type_attributes_json(function);
    if (!has(json, "\"functionCv\":3") || !has(json, "\"noexceptKind\":\"potentially-throwing\"") ||
        !has(json, "\"unprototyped\":false") || !has(json, "\"variadic\":true"))
        return false;

    Type exception_value{};
    exception_value.kind = TypeKind::Value;
    function.owner = &exception_value;
    json = editor_type_attributes_json(function);
    if (!has(json, "\"noexceptKind\":\"potentially-throwing\""))
        return false;
    exception_value.bound = 1;
    json = editor_type_attributes_json(function);
    if (!has(json, "\"noexceptKind\":\"nonthrowing\""))
        return false;
    function.owner = &dependent;
    function.bound = 1;
    function.variadic = false;
    json = editor_type_attributes_json(function);
    return has(json, "\"noexceptKind\":\"dependent\"") &&
        has(json, "\"unprototyped\":true") && has(json, "\"variadic\":false");
}

} // namespace sema

int main() { return sema::EditorTypeAttributesUnitTest() ? 0 : 1; }
