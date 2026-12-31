// SPDX-License-Identifier: Apache-2.0
// The exact genuine provider remains unchanged; this actual type alias
// requests the incomplete void specialization without defining an object.
#include "provider.cpp"
using VoidDemand=std::expected<void,cxrt::DispatchError>;
