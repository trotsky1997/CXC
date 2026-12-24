#pragma once

#include "coff_native_symbol_material.hpp"
#include <iosfwd>

namespace native { namespace link {

// Write the candidates in their original resolution input order.
// Returns without writing if material is unsuccessful. Throws
// std::invalid_argument if candidate identities or origin indices are invalid.
void write_coff_link_candidates_json(
    std::ostream& out, const CoffNativeSymbolMaterialResult& material);
void write_coff_link_candidates_json(std::ostream& out,
    const std::vector<std::string>& names, const NativeCrossObjectSymbols& resolved);

} } // namespace native::link
