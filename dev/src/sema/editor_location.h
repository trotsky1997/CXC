#pragma once

#include <cstdint>
#include <string>

class SourcePositions;

namespace syntax {
struct Decl;
struct Expr;
struct NameComponent;
class SyntaxUnit;
}

namespace sema {

enum class EditorColumnUnit : uint8_t
{
	Bytes
};

enum class EditorExtent : uint8_t
{
	Unknown,
	ByteRange
};

// A physical source range supplied by a source manager. End is exclusive.
// The caller must establish that both offsets belong to this file.
struct SourceByteRange
{
	std::string file;
	uint64_t beginByte = 0;
	uint64_t endByte = 0;
};

struct EditorLocation
{
	// Presumed file and line as returned by SourcePositions.
	std::string file;
	uint64_t line = 0;
	// One-based physical byte column, as returned by SourcePositions.
	uint64_t column = 0;
	EditorColumnUnit columnUnit = EditorColumnUnit::Bytes;
	bool hasPoint = false;
	EditorExtent extent = EditorExtent::Unknown;
	// Meaningful only for ByteRange. Its file may differ from the presumed file.
	SourceByteRange source;
};

// The opaque translation-unit location is never interpreted as a byte offset.
// A range must be supplied only when its physical provenance is known.
EditorLocation editor_location(const SourcePositions& positions, uint32_t location,
	const SourceByteRange* range = nullptr);

// Without supplied bounds, asks the source manager for a directly written
// identifier. Macro/translated/unknown input remains point-only. Explicit
// bounds must start at this identifier in the same physical source file.
EditorLocation editor_identifier_location(const SourcePositions& positions, uint32_t location,
	const std::string& writtenSpelling, const SourceByteRange* spellingBounds = nullptr);

// Tree locations retain the parser's expansion/presumed location semantics.
EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::Decl& decl,
	const SourceByteRange* range = nullptr);
EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::Expr& expr,
	const SourceByteRange* range = nullptr);
EditorLocation editor_location(const syntax::SyntaxUnit& unit, const syntax::NameComponent& name,
	const SourceByteRange* range = nullptr);

} // namespace sema
