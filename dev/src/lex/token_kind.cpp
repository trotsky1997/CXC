// Spelling table adapted from the CPPGM PA2 starter code
// (C) 2013 CPPGM Foundation www.cppgm.org. See NOTICE.

#include "lex/token_kind.h"

#include <cstring>

namespace {

const char* const kTokenKindNames[] = {
#define CPPGM_TOKEN_KIND_NAME(name) #name,
	CPPGM_TOKEN_KINDS(CPPGM_TOKEN_KIND_NAME)
#undef CPPGM_TOKEN_KIND_NAME
};

struct SimpleSpelling
{
	const char* text;
	TokenKind kind;
};

const SimpleSpelling kSimpleSpellings[] = {
	{ "alignas", TokenKind::KW_ALIGNAS },
	{ "alignof", TokenKind::KW_ALIGNOF },
	{ "asm", TokenKind::KW_ASM },
	{ "auto", TokenKind::KW_AUTO },
	{ "bool", TokenKind::KW_BOOL },
	{ "break", TokenKind::KW_BREAK },
	{ "case", TokenKind::KW_CASE },
	{ "catch", TokenKind::KW_CATCH },
	{ "char", TokenKind::KW_CHAR },
	{ "char16_t", TokenKind::KW_CHAR16_T },
	{ "char8_t", TokenKind::KW_CHAR8_T },
	{ "char32_t", TokenKind::KW_CHAR32_T },
	{ "class", TokenKind::KW_CLASS },
	{ "const", TokenKind::KW_CONST },
	{ "constexpr", TokenKind::KW_CONSTEXPR },
	{ "const_cast", TokenKind::KW_CONST_CAST },
	{ "continue", TokenKind::KW_CONTINUE },
	{ "decltype", TokenKind::KW_DECLTYPE },
	{ "default", TokenKind::KW_DEFAULT },
	{ "delete", TokenKind::KW_DELETE },
	{ "do", TokenKind::KW_DO },
	{ "double", TokenKind::KW_DOUBLE },
	{ "dynamic_cast", TokenKind::KW_DYNAMIC_CAST },
	{ "else", TokenKind::KW_ELSE },
	{ "enum", TokenKind::KW_ENUM },
	{ "explicit", TokenKind::KW_EXPLICIT },
	{ "export", TokenKind::KW_EXPORT },
	{ "extern", TokenKind::KW_EXTERN },
	{ "false", TokenKind::KW_FALSE },
	{ "float", TokenKind::KW_FLOAT },
	{ "for", TokenKind::KW_FOR },
	{ "friend", TokenKind::KW_FRIEND },
	{ "goto", TokenKind::KW_GOTO },
	{ "if", TokenKind::KW_IF },
	{ "inline", TokenKind::KW_INLINE },
	{ "int", TokenKind::KW_INT },
	{ "long", TokenKind::KW_LONG },
	{ "mutable", TokenKind::KW_MUTABLE },
	{ "namespace", TokenKind::KW_NAMESPACE },
	{ "new", TokenKind::KW_NEW },
	{ "noexcept", TokenKind::KW_NOEXCEPT },
	{ "nullptr", TokenKind::KW_NULLPTR },
	{ "operator", TokenKind::KW_OPERATOR },
	{ "private", TokenKind::KW_PRIVATE },
	{ "protected", TokenKind::KW_PROTECTED },
	{ "public", TokenKind::KW_PUBLIC },
	{ "register", TokenKind::KW_REGISTER },
	{ "reinterpret_cast", TokenKind::KW_REINTERPET_CAST },
	{ "return", TokenKind::KW_RETURN },
	{ "short", TokenKind::KW_SHORT },
	{ "signed", TokenKind::KW_SIGNED },
	{ "sizeof", TokenKind::KW_SIZEOF },
	{ "static", TokenKind::KW_STATIC },
	{ "static_assert", TokenKind::KW_STATIC_ASSERT },
	{ "static_cast", TokenKind::KW_STATIC_CAST },
	{ "struct", TokenKind::KW_STRUCT },
	{ "switch", TokenKind::KW_SWITCH },
	{ "template", TokenKind::KW_TEMPLATE },
	{ "this", TokenKind::KW_THIS },
	{ "thread_local", TokenKind::KW_THREAD_LOCAL },
	{ "throw", TokenKind::KW_THROW },
	{ "true", TokenKind::KW_TRUE },
	{ "try", TokenKind::KW_TRY },
	{ "typedef", TokenKind::KW_TYPEDEF },
	{ "typeid", TokenKind::KW_TYPEID },
	{ "typename", TokenKind::KW_TYPENAME },
	{ "union", TokenKind::KW_UNION },
	{ "unsigned", TokenKind::KW_UNSIGNED },
	{ "using", TokenKind::KW_USING },
	{ "virtual", TokenKind::KW_VIRTUAL },
	{ "void", TokenKind::KW_VOID },
	{ "volatile", TokenKind::KW_VOLATILE },
	{ "wchar_t", TokenKind::KW_WCHAR_T },
	{ "while", TokenKind::KW_WHILE },

	{ "{", TokenKind::OP_LBRACE },
	{ "<%", TokenKind::OP_LBRACE },
	{ "}", TokenKind::OP_RBRACE },
	{ "%>", TokenKind::OP_RBRACE },
	{ "[", TokenKind::OP_LSQUARE },
	{ "<:", TokenKind::OP_LSQUARE },
	{ "]", TokenKind::OP_RSQUARE },
	{ ":>", TokenKind::OP_RSQUARE },
	{ "(", TokenKind::OP_LPAREN },
	{ ")", TokenKind::OP_RPAREN },
	{ "|", TokenKind::OP_BOR },
	{ "bitor", TokenKind::OP_BOR },
	{ "^", TokenKind::OP_XOR },
	{ "xor", TokenKind::OP_XOR },
	{ "~", TokenKind::OP_COMPL },
	{ "compl", TokenKind::OP_COMPL },
	{ "&", TokenKind::OP_AMP },
	{ "bitand", TokenKind::OP_AMP },
	{ "!", TokenKind::OP_LNOT },
	{ "not", TokenKind::OP_LNOT },
	{ ";", TokenKind::OP_SEMICOLON },
	{ ":", TokenKind::OP_COLON },
	{ "...", TokenKind::OP_DOTS },
	{ "?", TokenKind::OP_QMARK },
	{ "::", TokenKind::OP_COLON2 },
	{ ".", TokenKind::OP_DOT },
	{ ".*", TokenKind::OP_DOTSTAR },
	{ "+", TokenKind::OP_PLUS },
	{ "-", TokenKind::OP_MINUS },
	{ "*", TokenKind::OP_STAR },
	{ "/", TokenKind::OP_DIV },
	{ "%", TokenKind::OP_MOD },
	{ "=", TokenKind::OP_ASS },
	{ "<", TokenKind::OP_LT },
	{ ">", TokenKind::OP_GT },
	{ "+=", TokenKind::OP_PLUSASS },
	{ "-=", TokenKind::OP_MINUSASS },
	{ "*=", TokenKind::OP_STARASS },
	{ "/=", TokenKind::OP_DIVASS },
	{ "%=", TokenKind::OP_MODASS },
	{ "^=", TokenKind::OP_XORASS },
	{ "xor_eq", TokenKind::OP_XORASS },
	{ "&=", TokenKind::OP_BANDASS },
	{ "and_eq", TokenKind::OP_BANDASS },
	{ "|=", TokenKind::OP_BORASS },
	{ "or_eq", TokenKind::OP_BORASS },
	{ "<<", TokenKind::OP_LSHIFT },
	{ ">>", TokenKind::OP_RSHIFT },
	{ ">>=", TokenKind::OP_RSHIFTASS },
	{ "<<=", TokenKind::OP_LSHIFTASS },
	{ "==", TokenKind::OP_EQ },
	{ "!=", TokenKind::OP_NE },
	{ "not_eq", TokenKind::OP_NE },
	{ "<=", TokenKind::OP_LE },
	{ ">=", TokenKind::OP_GE },
	{ "&&", TokenKind::OP_LAND },
	{ "and", TokenKind::OP_LAND },
	{ "||", TokenKind::OP_LOR },
	{ "or", TokenKind::OP_LOR },
	{ "++", TokenKind::OP_INC },
	{ "--", TokenKind::OP_DEC },
	{ ",", TokenKind::OP_COMMA },
	{ "->*", TokenKind::OP_ARROWSTAR },
	{ "->", TokenKind::OP_ARROW },
	// Append later-mode spellings so earlier spellings keep their index
	// and their probe position in the shared read-only table.
	{ "requires", TokenKind::KW_REQUIRES },
	{ "concept", TokenKind::KW_CONCEPT },
	{ "consteval", TokenKind::KW_CONSTEVAL },
	{ "constinit", TokenKind::KW_CONSTINIT },
	{ "co_await", TokenKind::KW_CO_AWAIT },
	{ "co_return", TokenKind::KW_CO_RETURN },
	{ "co_yield", TokenKind::KW_CO_YIELD },
	{ "<=>", TokenKind::OP_SPACESHIP },
	{ "^^", TokenKind::OP_REFLECT },
};

// "reinterpret_cast" is the longest simple spelling.
const uint32_t kMaxSimpleSpellingLength = 16;

uint32_t HashSpelling(const char* spelling, uint32_t length)
{
	// FNV-1a.
	uint32_t hash = 2166136261u;
	for (uint32_t i = 0; i < length; ++i)
		hash = (hash ^ static_cast<unsigned char>(spelling[i])) * 16777619u;
	return hash;
}

const uint32_t kSimpleSpellingCount = sizeof(kSimpleSpellings) / sizeof(kSimpleSpellings[0]);

// Open-addressed index of kSimpleSpellings: filled once, read-only after.
// Slots hold entry numbers, so the table stays within a few cache lines.
class SimpleSpellingIndex
{
public:
	SimpleSpellingIndex()
	{
		for (Slot& slot : slots_)
			slot.entry = kEmpty;
		for (uint32_t entry = 0; entry < kSimpleSpellingCount; ++entry)
		{
			const char* text = kSimpleSpellings[entry].text;
			const uint32_t length = static_cast<uint32_t>(std::strlen(text));
			uint32_t index = HashSpelling(text, length) & kMask;
			while (slots_[index].entry != kEmpty)
				index = (index + 1) & kMask;
			slots_[index].entry = static_cast<uint8_t>(entry);
			slots_[index].length = static_cast<uint8_t>(length);
		}
	}

	const SimpleSpelling* find(const char* spelling, uint32_t length) const
	{
		for (uint32_t index = HashSpelling(spelling, length) & kMask;; index = (index + 1) & kMask)
		{
			const Slot& slot = slots_[index];
			if (slot.entry == kEmpty)
				return nullptr;
			const SimpleSpelling& entry = kSimpleSpellings[slot.entry];
			if (slot.length == length && std::memcmp(entry.text, spelling, length) == 0)
				return &entry;
		}
	}

private:
	// A power of two, at least twice the entry count.
	static const uint32_t kSlots = 512;
	static const uint32_t kMask = kSlots - 1;
	static const uint8_t kEmpty = 0xFF;

	struct Slot
	{
		uint8_t entry;
		uint8_t length;
	};

	Slot slots_[kSlots];
};

static_assert(sizeof(kTokenKindNames) / sizeof(kTokenKindNames[0]) == static_cast<unsigned>(TokenKind::Count),
	"one name per token kind");
static_assert(
	kSimpleSpellingCount * 2 <= 512 && kSimpleSpellingCount < 0xFF, "SimpleSpellingIndex needs a larger table");

// Each kind's primary and alternative spelling, indexed by kind (built
// once from the spelling table, where a kind's primary spelling comes
// first).
class KindSpellings
{
public:
	KindSpellings()
	{
		for (uint32_t kind = 0; kind < kKindCount; ++kind)
		{
			primary_[kind] = "";
			alternative_[kind] = nullptr;
		}
		for (const SimpleSpelling& entry : kSimpleSpellings)
		{
			const uint32_t kind = static_cast<uint32_t>(entry.kind);
			if (primary_[kind][0] == '\0')
				primary_[kind] = entry.text;
			else if (alternative_[kind] == nullptr)
				alternative_[kind] = entry.text;
		}
		primary_[static_cast<unsigned>(TokenKind::KW_RESTRICT)] = "restrict";
		primary_[static_cast<unsigned>(TokenKind::KW_TYPEOF)] = "typeof";
		primary_[static_cast<unsigned>(TokenKind::KW_TYPEOF_UNQUAL)] = "typeof_unqual";
	}

	const char* spelling(TokenKind kind, bool alternative) const
	{
		const uint32_t index = static_cast<uint32_t>(kind);
		return alternative && alternative_[index] != nullptr ? alternative_[index] : primary_[index];
	}

private:
	static const uint32_t kKindCount = sizeof(kTokenKindNames) / sizeof(kTokenKindNames[0]);
	const char* primary_[kKindCount];
	const char* alternative_[kKindCount];
};

} // namespace

const char* TokenKindName(TokenKind kind)
{
	return kTokenKindNames[static_cast<unsigned>(kind)];
}

const char* TokenKindSpelling(TokenKind kind, bool alternative)
{
	static const KindSpellings spellings;
	return spellings.spelling(kind, alternative);
}

const char* TokenKindSpelling(TokenKind kind)
{
	return TokenKindSpelling(kind, false);
}

bool FindSimpleToken(const char* spelling, uint32_t length, TokenKind& kind)
{
	static const SimpleSpellingIndex index;
	if (length > kMaxSimpleSpellingLength)
		return false;
	const SimpleSpelling* entry = index.find(spelling, length);
	if (entry == nullptr)
		return false;
	kind = entry->kind;
	return true;
}

static bool FindCTypeof(const char* spelling, uint32_t length, CEdition edition, bool gnu, TokenKind& kind)
{
	const bool reserved = spelling[0] == '_' && spelling[1] == '_';
	if (reserved)
	{
		spelling += 2;
		length -= 2;
		if (spelling[length - 2] == '_' && spelling[length - 1] == '_')
			length -= 2;
	}
	if (length == 6 && (reserved || gnu || edition >= CEdition::C23) && std::memcmp(spelling, "typeof", 6) == 0)
	{
		kind = TokenKind::KW_TYPEOF;
		return true;
	}
	if (length == 13 && (reserved || edition >= CEdition::C23) && std::memcmp(spelling, "typeof_unqual", 13) == 0)
	{
		kind = TokenKind::KW_TYPEOF_UNQUAL;
		return true;
	}
	return false;
}

bool FindCKeyword(const char* spelling, uint32_t length, CEdition edition, bool gnu, TokenKind& kind)
{
	if (FindSimpleToken(spelling, length, kind))
	{
		switch (kind)
		{
		case TokenKind::KW_AUTO:
			if (edition < CEdition::C23)
				kind = TokenKind::KW_REGISTER;
			return true;
		case TokenKind::KW_INLINE:
			return gnu || edition >= CEdition::C99;
		case TokenKind::KW_ASM:
			return gnu;
		case TokenKind::KW_ALIGNAS:
		case TokenKind::KW_ALIGNOF:
		case TokenKind::KW_BOOL:
		case TokenKind::KW_CONSTEXPR:
		case TokenKind::KW_FALSE:
		case TokenKind::KW_NULLPTR:
		case TokenKind::KW_STATIC_ASSERT:
		case TokenKind::KW_THREAD_LOCAL:
		case TokenKind::KW_TRUE:
			return edition >= CEdition::C23;
		case TokenKind::KW_BREAK:
		case TokenKind::KW_CASE:
		case TokenKind::KW_CHAR:
		case TokenKind::KW_CONST:
		case TokenKind::KW_CONTINUE:
		case TokenKind::KW_DEFAULT:
		case TokenKind::KW_DO:
		case TokenKind::KW_DOUBLE:
		case TokenKind::KW_ELSE:
		case TokenKind::KW_ENUM:
		case TokenKind::KW_EXTERN:
		case TokenKind::KW_FLOAT:
		case TokenKind::KW_FOR:
		case TokenKind::KW_GOTO:
		case TokenKind::KW_IF:
		case TokenKind::KW_INT:
		case TokenKind::KW_LONG:
		case TokenKind::KW_REGISTER:
		case TokenKind::KW_RETURN:
		case TokenKind::KW_SHORT:
		case TokenKind::KW_SIGNED:
		case TokenKind::KW_SIZEOF:
		case TokenKind::KW_STATIC:
		case TokenKind::KW_STRUCT:
		case TokenKind::KW_SWITCH:
		case TokenKind::KW_TYPEDEF:
		case TokenKind::KW_UNION:
		case TokenKind::KW_UNSIGNED:
		case TokenKind::KW_VOID:
		case TokenKind::KW_VOLATILE:
		case TokenKind::KW_WHILE:
			return true;
		default:
			break;
		}
	}
	if (length == 8 && spelling[0] == 'r' && edition >= CEdition::C99 && std::memcmp(spelling, "restrict", 8) == 0)
	{
		kind = TokenKind::KW_RESTRICT;
		return true;
	}
	if (length >= 6 && (spelling[0] == 't' || spelling[0] == '_') && FindCTypeof(spelling, length, edition, gnu, kind))
		return true;
	const struct
	{
		const char* name;
		TokenKind kind;
	} words[] = { { "_Bool", TokenKind::KW_BOOL }, { "_Static_assert", TokenKind::KW_STATIC_ASSERT },
		{ "_Alignas", TokenKind::KW_ALIGNAS }, { "_Alignof", TokenKind::KW_ALIGNOF },
		{ "_Thread_local", TokenKind::KW_THREAD_LOCAL } };
	if (length > 1 && spelling[0] == '_')
		for (const auto& word : words)
			if (std::strlen(word.name) == length && std::memcmp(word.name, spelling, length) == 0)
			{
				kind = word.kind;
				return true;
			}
	return false;
}

bool IsAssignmentOperator(TokenKind kind)
{
	switch (kind)
	{
	case TokenKind::OP_ASS:
	case TokenKind::OP_PLUSASS:
	case TokenKind::OP_MINUSASS:
	case TokenKind::OP_STARASS:
	case TokenKind::OP_DIVASS:
	case TokenKind::OP_MODASS:
	case TokenKind::OP_XORASS:
	case TokenKind::OP_BANDASS:
	case TokenKind::OP_BORASS:
	case TokenKind::OP_LSHIFTASS:
	case TokenKind::OP_RSHIFTASS:
		return true;
	default:
		return false;
	}
}
