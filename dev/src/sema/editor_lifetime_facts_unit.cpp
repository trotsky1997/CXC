#include "sema/editor_lifetime_facts.h"

#include <cassert>
#include <type_traits>

namespace sema {
namespace {

static_assert(std::is_enum<EditorLifetimeObservationKind>::value,
	"lifetime observation kind must remain a typed enum");
static_assert(sizeof(EditorLifetimeObservationKind) == sizeof(uint8_t),
	"lifetime observation kind must retain its serialized width");

void UnknownObservationHasNoClaimedIdentity()
{
	const EditorLifetimeObservation observation;
	assert(observation.kind == EditorLifetimeObservationKind::Unknown);
	assert(!observation.point.known);
	assert(!observation.object.known);
	assert(observation.type.empty());
}

void KnownIdentityIsExplicit()
{
	EditorLifetimeObservation observation;
	observation.kind = EditorLifetimeObservationKind::ReturnsKnownLocalStorageReference;
	observation.point.file = "unit.cpp";
	observation.point.byte = 0;
	observation.point.known = true;
	observation.object.value = 17;
	observation.object.known = true;
	observation.type = "int&";

	assert(observation.kind == EditorLifetimeObservationKind::ReturnsKnownLocalStorageReference);
	assert(observation.point.known && observation.point.byte == 0);
	assert(observation.object.known && observation.object.value == 17);
	assert(observation.type == "int&");
}

} // namespace
} // namespace sema

// The repository's unit harness may call these functions directly when linked
// into its test target. Keeping them non-static avoids requiring a test
// framework dependency in this source file.
void EditorLifetimeFactsUnit_UnknownObservationHasNoClaimedIdentity()
{
	sema::UnknownObservationHasNoClaimedIdentity();
}

void EditorLifetimeFactsUnit_KnownIdentityIsExplicit()
{
	sema::KnownIdentityIsExplicit();
}
