#include "sema/editor_location.h"

#include "preprocess/preprocessor.h"

namespace sema {
namespace {

bool usable_range(const SourceByteRange& range)
{
	return !range.file.empty() && range.beginByte <= range.endByte;
}

} // namespace

EditorLocation editor_location(const SourcePositions& positions, uint32_t location,
	const SourceByteRange* range)
{
	EditorLocation result;
	result.file = positions.file_of(location);
	result.line = positions.line_of(location);
	result.column = positions.column_of(location);
	result.hasPoint = !result.file.empty() && result.line != 0 && result.column != 0;
	if (range && usable_range(*range))
	{
		result.extent = EditorExtent::ByteRange;
		result.source = *range;
	}
	return result;
}

EditorLocation editor_identifier_location(const SourcePositions& positions, uint32_t location,
	const std::string& writtenSpelling, const SourceByteRange* spellingBounds)
{
	EditorLocation result = editor_location(positions, location);
	if (writtenSpelling.empty())
		return result;
	if (!spellingBounds)
	{
		WrittenIdentifierRange written;
		if (positions.written_identifier_range(location, writtenSpelling, written))
		{
			result.extent = EditorExtent::ByteRange;
			result.source = SourceByteRange{written.file, written.begin_byte, written.end_byte};
		}
		return result;
	}
	if (!usable_range(*spellingBounds)) return result;
	const uint64_t available = spellingBounds->endByte - spellingBounds->beginByte;
	if (writtenSpelling.size() > available)
		return result;
	result.extent = EditorExtent::ByteRange;
	result.source = *spellingBounds;
	result.source.endByte = result.source.beginByte + static_cast<uint64_t>(writtenSpelling.size());
	return result;
}

} // namespace sema
