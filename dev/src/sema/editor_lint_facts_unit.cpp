#include "sema/editor_lint_facts.h"

#include <cassert>
#include <limits>
#include <sstream>
#include <string>

namespace {

sema::Type MakeFundamental(FundamentalType fundamental)
{
	sema::Type type{};
	type.kind = sema::TypeKind::Fundamental;
	type.fundamental = fundamental;
	return type;
}

bool Classify(const sema::Type& source, const sema::Type& destination,
	sema::ValueConversion second, sema::EditorConversionLint& kind)
{
	sema::Conversion conversion{};
	conversion.form = sema::ConversionForm::Standard;
	conversion.rank = sema::ConversionRank::Conversion;
	conversion.second = second;
	conversion.result = &destination;
	conversion.target = &destination;
	sema::ExprFacts facts{};
	facts.type = &source;
	facts.conversion = &conversion;
	return sema::ClassifyEditorConversion(facts, kind);
}

void TestClassification()
{
	const sema::Type signedChar = MakeFundamental(FundamentalType::SignedChar);
	const sema::Type unsignedChar = MakeFundamental(FundamentalType::UnsignedChar);
	const sema::Type boolean = MakeFundamental(FundamentalType::Bool);
	const sema::Type floating = MakeFundamental(FundamentalType::Float);
	const sema::Type doubleType = MakeFundamental(FundamentalType::Double);
	sema::EditorConversionLint kind{};
	assert(Classify(signedChar, unsignedChar, sema::ValueConversion::IntegralConversion, kind));
	assert(kind == sema::EditorConversionLint::IntegerRangeExclusion);
	assert(Classify(unsignedChar, signedChar, sema::ValueConversion::IntegralConversion, kind));
	assert(!Classify(boolean, unsignedChar, sema::ValueConversion::IntegralConversion, kind));
	assert(!Classify(signedChar, signedChar, sema::ValueConversion::IntegralConversion, kind));
	assert(Classify(floating, signedChar, sema::ValueConversion::FloatingIntegral, kind));
	assert(kind == sema::EditorConversionLint::FloatToIntDomain);
	assert(!Classify(signedChar, floating, sema::ValueConversion::FloatingIntegral, kind));
	assert(Classify(doubleType, floating, sema::ValueConversion::FloatingConversion, kind));
	assert(kind == sema::EditorConversionLint::FloatWidthReduction);
	assert(!Classify(floating, doubleType, sema::ValueConversion::FloatingPromotion, kind));

	sema::ExprFacts missing{};
	assert(!sema::ClassifyEditorConversion(missing, kind));
	sema::Conversion conversion{};
	conversion.second = sema::ValueConversion::IntegralConversion;
	conversion.result = &unsignedChar;
	conversion.rank = sema::ConversionRank::UserDefined;
	missing.type = &signedChar;
	missing.conversion = &conversion;
	assert(!sema::ClassifyEditorConversion(missing, kind));
}

void TestDiscardedCall()
{
    sema::Type valueType = MakeFundamental(FundamentalType::Int);
    sema::Type voidType = MakeFundamental(FundamentalType::Void);
    sema::Entity entity{};
    sema::ExprFacts facts{};
    facts.type = &valueType; facts.flags = sema::kDirectCall; facts.entity = &entity;
    syntax::CallExpr call{}; call.kind=syntax::ExprKind::Call; call.location=7; call.facts=&facts;
    syntax::ExpressionStmt stmt{}; stmt.kind=syntax::StmtKind::Expression; stmt.location=6; stmt.expression=&call;
    assert(sema::DiscardedDirectNonvoidCall(stmt)==&call);
    syntax::ParenExpr wrapper{}; wrapper.kind=syntax::ExprKind::Paren; wrapper.inner=&call;
    stmt.expression=&wrapper; assert(sema::DiscardedDirectNonvoidCall(stmt)==&call);
    facts.type=&voidType; assert(!sema::DiscardedDirectNonvoidCall(stmt));
    facts.type=&valueType; facts.flags=0; assert(!sema::DiscardedDirectNonvoidCall(stmt));
}

void TestJson()
{
	sema::EditorConversionFact first{};
	first.kind = sema::EditorConversionLint::IntegerRangeExclusion;
	first.point.known = true;
	first.point.file = "a\"\\\n.cpp";
	first.point.byte = std::numeric_limits<uint64_t>::max();
	first.sourceType = "int";
	first.destinationType = "unsigned char";
	sema::EditorConversionFact second{};
	second.kind = sema::EditorConversionLint::FloatToIntDomain;
	second.sourceType = "double";
	second.destinationType = "int";
	std::vector<sema::EditorConversionFact> records;
	records.push_back(first);
	records.push_back(second);
	std::ostringstream out;
	sema::WriteEditorConversionFacts(out, records);
	const std::string expected =
		"[{\"kind\":\"integer-range-exclusion\",\"point\":{\"file\":\"a\\\"\\\\\\u000a.cpp\","
		"\"byte\":18446744073709551615},\"sourceType\":\"int\",\"destinationType\":\"unsigned char\"},"
		"{\"kind\":\"float-to-int-domain\",\"point\":null,\"sourceType\":\"double\",\"destinationType\":\"int\"}]";
	assert(out.str() == expected);
	std::ostringstream empty;
	sema::WriteEditorConversionFacts(empty, {});
	assert(empty.str() == "[]");
}

} // namespace

int main()
{
	TestClassification();
	TestDiscardedCall();
	TestJson();
}
