#include "preprocess/macro/feature_probes.h"

#include <cstring>
#include <string>

#include "lex/gnu_builtins.h"

namespace {

// The C++11 language features (Clang's names), all of which this
// implementation provides, and the C11 _Atomic extension (`c_atomic`).
const char* const kLanguageFeatures[] = { "c_atomic", "cxx_access_control_sfinae", "cxx_alias_templates", "cxx_alignas",
	"cxx_alignof", "cxx_atomic", "cxx_attributes", "cxx_auto_type", "cxx_constexpr", "cxx_decltype",
	"cxx_decltype_incomplete_return_types", "cxx_default_function_template_args", "cxx_defaulted_functions",
	"cxx_delegating_constructors", "cxx_deleted_functions", "cxx_explicit_conversions", "cxx_generalized_initializers",
	"cxx_implicit_moves", "cxx_inheriting_constructors", "cxx_inline_namespaces", "cxx_lambdas",
	"cxx_local_type_template_args", "cxx_noexcept", "cxx_nonstatic_member_init", "cxx_nullptr", "cxx_override_control",
	"cxx_range_for", "cxx_raw_string_literals", "cxx_reference_qualified_functions", "cxx_rvalue_references",
	"cxx_static_assert", "cxx_strong_enums", "cxx_thread_local", "cxx_trailing_return", "cxx_unicode_literals",
	"cxx_unrestricted_unions", "cxx_user_literals", "cxx_variadic_templates" };

bool Equals(const char* entry, const char* spelling, uint32_t length)
{
	return std::strlen(entry) == length && std::memcmp(entry, spelling, length) == 0;
}

struct LanguageFeature
{
	const char* name;
	const char* value;
	unsigned language;
};

const LanguageFeature kLanguageMacros[] = { { "alias_templates", "200704L", 11 }, { "attributes", "200809L", 11 },
	{ "constexpr", "200704L", 11 }, { "decltype", "200707L", 11 }, { "delegating_constructors", "200604L", 11 },
	{ "inheriting_constructors", "200802L", 11 }, { "initializer_lists", "200806L", 11 }, { "lambdas", "200907L", 11 },
	{ "nsdmi", "200809L", 11 }, { "range_based_for", "200907L", 11 }, { "raw_strings", "200710L", 11 },
	{ "ref_qualifiers", "200710L", 11 }, { "rvalue_reference", "200610L", 11 }, { "rvalue_references", "200610L", 11 },
	{ "static_assert", "200410L", 11 }, { "threadsafe_static_init", "200806L", 11 },
	{ "unicode_characters", "200704L", 11 }, { "unicode_literals", "200710L", 11 },
	{ "user_defined_literals", "200809L", 11 }, { "variadic_templates", "200704L", 11 },
	{ "aggregate_nsdmi", "201304L", 14 }, { "binary_literals", "201304L", 14 }, { "constexpr", "201304L", 14 },
	{ "decltype_auto", "201304L", 14 }, { "digit_separators", "201309L", 14 }, { "generic_lambdas", "201304L", 14 },
	{ "init_captures", "201304L", 14 }, { "return_type_deduction", "201304L", 14 },
	{ "sized_deallocation", "201309L", 14 }, { "variable_templates", "201304L", 14 },
	{ "aggregate_bases", "201603L", 17 }, { "capture_star_this", "201603L", 17 }, { "constexpr", "201603L", 17 },
	{ "deduction_guides", "201703L", 17 }, { "enumerator_attributes", "201411L", 17 },
	{ "namespace_attributes", "201411L", 17 }, { "hex_float", "201603L", 17 }, { "fold_expressions", "201603L", 17 },
	{ "guaranteed_copy_elision", "201606L", 17 }, { "if_constexpr", "201606L", 17 },
	{ "inline_variables", "201606L", 17 }, { "nested_namespace_definitions", "201411L", 17 },
	{ "noexcept_function_type", "201510L", 17 }, { "nontype_template_args", "201411L", 17 },
	{ "nontype_template_parameter_auto", "201606L", 17 }, { "range_based_for", "201603L", 17 },
	{ "static_assert", "201411L", 17 }, { "structured_bindings", "201606L", 17 }, { "template_auto", "201606L", 17 },
	{ "template_template_args", "201611L", 17 }, { "variadic_using", "201611L", 17 }, { "char8_t", "202207L", 20 },
	{ "concepts", "201907L", 20 }, { "conditional_explicit", "201806L", 20 },
	{ "consteval", "201811L", 20 }, { "constexpr_dynamic_alloc", "201907L", 20 },
	{ "constinit", "201907L", 20 }, { "impl_coroutine", "201902L", 20 }, { "impl_three_way_comparison", "201907L", 20 },
	{ "using_enum", "201907L", 20 } };

} // namespace

bool IsProvidedFeature(const char* spelling, uint32_t length, const FeatureModes& modes, bool extension)
{
	if (length > 4 && std::memcmp(spelling, "__", 2) == 0 && std::memcmp(spelling + length - 2, "__", 2) == 0)
	{
		spelling += 2;
		length -= 4;
	}
	if (modes.language == 0 && length >= 4 && std::memcmp(spelling, "cxx_", 4) == 0)
		return false;
	if (modes.language == 0 && length > 2 && spelling[0] == 'c' && spelling[1] == '_')
	{
		static const char* const c11[] = { "c_alignas", "c_alignof", "c_atomic", "c_generic_selections",
			"c_static_assert", "c_thread_local" };
		for (const char* feature : c11)
			if (Equals(feature, spelling, length))
				return modes.c_edition >= CEdition::C11 || (extension && !modes.pedantic_errors);
		return false;
	}
	if (Equals("cxx_exceptions", spelling, length))
		return modes.exceptions;
	if (Equals("cxx_rtti", spelling, length))
		return modes.rtti;
	if (Equals("gnu_asm", spelling, length))
		return true;
	if (Equals("overloadable_unmarked", spelling, length))
		return extension && !modes.pedantic_errors;
	if (Equals("cxx_char8_t", spelling, length) || Equals("cxx_consteval", spelling, length) ||
		Equals("cxx_constinit", spelling, length))
		return modes.language >= 20;
	if (Equals("cxx_binary_literals", spelling, length))
		return modes.language >= 14 || (extension && !modes.pedantic_errors);
	if (Equals("cxx_init_captures", spelling, length) || Equals("cxx_variable_templates", spelling, length))
		return modes.language >= 14 || (extension && !modes.pedantic_errors);
	static const char* const kCxx14[] = { "cxx_aggregate_nsdmi", "cxx_contextual_conversions", "cxx_decltype_auto",
		"cxx_generic_lambdas", "cxx_relaxed_constexpr", "cxx_return_type_deduction" };
	for (const char* feature : kCxx14)
		if (Equals(feature, spelling, length))
			return modes.language >= 14;
	for (const char* feature : kLanguageFeatures)
	{
		if (Equals(feature, spelling, length))
			return true;
	}
	// A trait feature names the trait `__name`; of the transforms only
	// `underlying_type` is one.
	if ((length > 3 && std::memcmp(spelling, "is_", 3) == 0) || (length > 4 && std::memcmp(spelling, "has_", 4) == 0) ||
		Equals("underlying_type", spelling, length))
	{
		const std::string trait = "__" + std::string(spelling, length);
		GnuTrait found;
		return FindGnuTrait(trait.data(), static_cast<uint32_t>(trait.size()), found) &&
			(!IsGnuTypeTransform(found) || found == GnuTrait::UnderlyingType);
	}
	return false;
}

std::string LanguageFeatureMacros(const FeatureModes& modes)
{
	std::string text;
	if (modes.exceptions)
		text += "#define __cpp_exceptions 199711L\n";
	if (modes.rtti)
		text += "#define __cpp_rtti 199711L\n";
	for (const LanguageFeature& feature : kLanguageMacros)
	{
		if (feature.language > modes.language)
			continue;
		if (feature.language > 11)
			text += std::string("#undef __cpp_") + feature.name + "\n";
		text += std::string("#define __cpp_") + feature.name + " " + feature.value + "\n";
	}
	return text;
}

bool IsLanguageFeatureMacro(const char* spelling, uint32_t length)
{
	if (length < 7 || std::memcmp(spelling, "__cpp_", 6) != 0)
		return false;
	if (Equals("exceptions", spelling + 6, length - 6) || Equals("rtti", spelling + 6, length - 6))
		return true;
	for (const LanguageFeature& feature : kLanguageMacros)
		if (Equals(feature.name, spelling + 6, length - 6))
			return true;
	return false;
}
