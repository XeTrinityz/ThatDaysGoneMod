#pragma once

#include "sdk/call.h"
#include "sdk/ue.h"

#include <optional>
#include <string_view>

// A GameplayTag is a struct that holds one name. Its layout is found by reflection.
namespace tdgm::game::tags {

// Game thread. The tag held by a GameplayTag struct of the given type at base, such as an element of a tag array.
// Empty when the type is not a GameplayTag.
std::optional<sdk::ue::FName> Read(const void* base, sdk::ue::UStruct* type);

// Writes a GameplayTag parameter. Refused, and logged once, unless the parameter is a GameplayTag struct.
bool Set(sdk::call::Params& params, std::string_view param, sdk::ue::FName tag);

}
