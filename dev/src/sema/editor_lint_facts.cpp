#include "sema/editor_lint_facts.h"

#include <string>

#include "sema/semantic_dump.h"
#include "types/fundamental_type.h"

namespace sema {
namespace {

struct IntegerRange
{
	unsigned positiveBits;
	bool negative;
};

// For the supported target integer representations, signed integers have
// one sign bit and unsigned integers have no sign bit. No host integer
// arithmetic on the represented values is needed, including for int128.
bool IntegerTypeRange(const Type& type, IntegerRange& range)
{
	if (type.kind != TypeKind::Fundamental)
		return false;
	bool negative = false;
	switch (type.fundamental)
	{
	case FundamentalType::Bool:
		range = {1, false};
		return true;
	case FundamentalType::SignedChar:
	case FundamentalType::ShortInt:
	case FundamentalType::Int:
	case FundamentalType::LongInt:
	case FundamentalType::LongLongInt:
	case FundamentalType::Int128:
		negative = true;
		break;
	case FundamentalType::Char:
		negative = !type.plain_char_unsigned;
		break;
	case FundamentalType::UnsignedChar:
	case FundamentalType::UnsignedShortInt:
	case FundamentalType::UnsignedInt:
	case FundamentalType::UnsignedLongInt:
	case FundamentalType::UnsignedLongLongInt:
	case FundamentalType::UnsignedInt128:
	case FundamentalType::Char8T:
	case FundamentalType::Char16T:
	case FundamentalType::Char32T:
		break;
	default:
		// In particular, wchar_t signedness is not recorded here.
		return false;
	}
	const unsigned bytes = FundamentalTypeSize(type.fundamental, type.target);
	if (!bytes || bytes > 16)
		return false;
	range = {bytes * 8u - (negative ? 1u : 0u), negative};
	return true;
}

// Storage size can include padding, notably for long double. Use the
// target's floating representation and the type's binary128 flag instead.
// Unknown representations are deliberately left unclassified.
unsigned FloatWidth(const Type& type)
{
	if (type.kind != TypeKind::Fundamental || !IsFloatingFundamental(type.fundamental))
		return 0;
	const FundamentalType rep = FloatingRepresentation(type.fundamental, type.target);
	switch (rep)
	{
	case FundamentalType::Float16:
	case FundamentalType::StorageHalf:
	case FundamentalType::BFloat16:
		return 16;
	case FundamentalType::Float:
	case FundamentalType::Float32:
		return 32;
	case FundamentalType::Double:
	case FundamentalType::Float64:
	case FundamentalType::Float32x:
		return 64;
	case FundamentalType::Float128:
	case FundamentalType::GnuFloat128:
		return 128;
	case FundamentalType::LongDouble:
	case FundamentalType::Float64x:
		return type.binary128 ? 128 : 0;
	default:
		return 0;
	}
}

bool IsFloatType(const Type& type)
{
	return type.kind == TypeKind::Fundamental && IsFloatingFundamental(type.fundamental);
}

class Collector : public EditorWalkVisitor
{
public:
	Collector(const EditorLintSource& source, std::vector<EditorConversionFact>& out)
		: source_(source), out_(out) {}

	void expression(const syntax::Expr& expr) override
	{
		const ExprFacts* facts = source_.facts(expr);
		EditorConversionLint kind;
		if (!facts || !ClassifyEditorConversion(*facts, kind))
			return;
		EditorConversionFact record;
		record.kind = kind;
		record.point = source_.point(expr);
		if (!record.point.known)
			record.point = EditorBytePoint{};
		AppendTypeSpelling(facts->type, record.sourceType);
		AppendTypeSpelling(facts->conversion->result, record.destinationType);
		out_.push_back(record);
	}

private:
	const EditorLintSource& source_;
	std::vector<EditorConversionFact>& out_;
};

const char* KindName(EditorConversionLint kind)
{
	switch (kind)
	{
	case EditorConversionLint::IntegerRangeExclusion: return "integer-range-exclusion";
	case EditorConversionLint::FloatWidthReduction: return "float-width-reduction";
	case EditorConversionLint::FloatToIntDomain: return "float-to-int-domain";
	}
	return "unknown";
}

void WriteString(std::ostream& out, const std::string& text)
{
	static const char hex[] = "0123456789abcdef";
	out.put('"');
	for (unsigned char c : text)
	{
		if (c == '"' || c == '\\')
		{
			out.put('\\');
			out.put(static_cast<char>(c));
		}
		else if (c < 0x20)
		{
			out << "\\u00";
			out.put(hex[c >> 4]);
			out.put(hex[c & 15]);
		}
		else
			out.put(static_cast<char>(c));
	}
	out.put('"');
}

// Independent of the stream's integer formatting flags and locale.
void WriteUnsigned(std::ostream& out, uint64_t value)
{
	char digits[20];
	unsigned count = 0;
	do
	{
		digits[count++] = static_cast<char>('0' + value % 10);
		value /= 10;
	} while (value);
	while (count)
		out.put(digits[--count]);
}

} // namespace

bool ClassifyEditorConversion(const ExprFacts& facts, EditorConversionLint& kind)
{
	const Conversion* conversion = facts.conversion;
	if (!facts.type || !conversion || !conversion->result ||
		conversion->form == ConversionForm::Ellipsis ||
		conversion->rank == ConversionRank::UserDefined ||
		conversion->constructor || conversion->argument || conversion->after ||
		(facts.flags & kUserConverted))
		return false;
	const Type& source = *facts.type;
	const Type& destination = *conversion->result;
	IntegerRange from, to;
	switch (conversion->second)
	{
	case ValueConversion::IntegralConversion:
		if (!IntegerTypeRange(source, from) || !IntegerTypeRange(destination, to))
			return false;
		if ((from.negative && !to.negative) || from.positiveBits > to.positiveBits)
		{
			kind = EditorConversionLint::IntegerRangeExclusion;
			return true;
		}
		return false;
	case ValueConversion::FloatingConversion:
	{
		const unsigned sourceWidth = FloatWidth(source);
		const unsigned destinationWidth = FloatWidth(destination);
		if (sourceWidth && destinationWidth && destinationWidth < sourceWidth)
		{
			kind = EditorConversionLint::FloatWidthReduction;
			return true;
		}
		return false;
	}
	case ValueConversion::FloatingIntegral:
		if (IsFloatType(source) && IntegerTypeRange(destination, to))
		{
			kind = EditorConversionLint::FloatToIntDomain;
			return true;
		}
		return false;
	default:
		return false;
	}
}

const syntax::Expr* DiscardedDirectNonvoidCall(const syntax::ExpressionStmt& statement)
{
    if (!statement.location) return nullptr;
    const syntax::Expr* expr = statement.expression;
    while (expr && expr->kind == syntax::ExprKind::Paren)
        expr = static_cast<const syntax::ParenExpr*>(expr)->inner;
    if (!expr || !expr->location || expr->kind != syntax::ExprKind::Call || !expr->facts) return nullptr;
    const auto& facts = *expr->facts;
    if (!(facts.flags & kDirectCall) || !facts.entity || !facts.type) return nullptr;
    switch (facts.type->kind)
    {
    case TypeKind::Fundamental: return facts.type->fundamental == FundamentalType::Void ? nullptr : expr;
    case TypeKind::Class: case TypeKind::Enum: case TypeKind::Pointer: case TypeKind::MemberPointer: return expr;
    default: return nullptr;
    }
}

std::vector<EditorConversionFact> CollectEditorConversionFacts(
	const syntax::TranslationUnit& unit, const EditorLintSource& source,
	EditorWalkOptions options)
{
	std::vector<EditorConversionFact> records;
	Collector collector(source, records);
	WalkEditorFacts(unit, collector, options);
	return records;
}

void WriteEditorConversionFacts(std::ostream& out,
	const std::vector<EditorConversionFact>& records)
{
	out.put('[');
	bool first = true;
	for (const EditorConversionFact& record : records)
	{
		if (!first)
			out.put(',');
		first = false;
		out << "{\"kind\":";
		WriteString(out, KindName(record.kind));
		out << ",\"point\":";
		if (record.point.known)
		{
			out << "{\"file\":";
			WriteString(out, record.point.file);
			out << ",\"byte\":";
			WriteUnsigned(out, record.point.byte);
			out.put('}');
		}
		else
			out << "null";
		out << ",\"sourceType\":";
		WriteString(out, record.sourceType);
		out << ",\"destinationType\":";
		WriteString(out, record.destinationType);
		out.put('}');
	}
	out.put(']');
}

} // namespace sema
