#pragma once

namespace sema {

struct Binding;

// Returns the nearest earlier visible local declaration shadowed by binding,
// or null when the source-backed lexical facts are insufficient.
const Binding* EditorShadowedBinding(const Binding& binding);

} // namespace sema
