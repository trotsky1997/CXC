#pragma once

#include <cstdio>
#include <string>

#include "lowir/definition_text.h"
#include "lowir/program.h"

namespace lowir {

// Serializes a program as canonical LowIR text (lowir.md "Program
// Structure"): declared globals, declared functions, global definitions,
// function definitions, object aliases and equivalent-entry facts, each phase in declaration
// order; metadata in one bracket per item, in a fixed key order; literals
// by value. Unnamed temporaries, slots and blocks print the presentation
// names their kinds give them (lowir/local_names.h).
void write_program(const Program& program, std::string& out);

// One concrete definition in the current program. For the incremental
// observer only. Location records are excluded and the signature uses
// parameter ordinals so source coordinates cannot masquerade as ABI edits.
void write_definition_observation(const Program&, SymbolId, std::string& boundary, std::string& definition);

// The same text streamed to a file through a bounded buffer. Returns false
// if the file cannot be written.
bool write_program_file(const Program& program, const std::string& path);

// The function-definition phase written as each definition completes, so
// its body can be released at once: a bounded buffer that spills to an
// anonymous temporary file. write_program_file with a stream writes the
// other phases around it in canonical order.
class DefinitionStream : public DefinitionSink
{
public:
	DefinitionStream() = default;
	~DefinitionStream();

	DefinitionStream(const DefinitionStream&) = delete;
	DefinitionStream& operator=(const DefinitionStream&) = delete;

	// Appends the definition's text (the program's order of definitions
	// is the order of appends unless reordered).
	void append(const Program& program, SymbolId function) override;
	void reorder(const std::vector<uint32_t>& appends) override { text_.reorder(appends); }
	bool empty() const { return text_.empty(); }
	// Returns false if the spill or destination could not be used.
	bool copy_to(std::FILE* file);

private:
	detail::DefinitionText text_;
};

bool write_program_file(const Program& program, DefinitionStream& definitions, const std::string& path);

} // namespace lowir
