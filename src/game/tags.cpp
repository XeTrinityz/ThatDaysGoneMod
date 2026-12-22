#include "game/tags.h"

#include "xt/core/log.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstring>
#include <set>
#include <string>

namespace tdgm::game::tags {
namespace {

namespace names = sdk::names;
using sdk::ue::FName;

// Game thread only.
std::set<std::string> refusals;

void RefuseOnce(std::string_view where)
{
    if (refusals.emplace(where).second) {
        xt::log::Error("tags: {} is not a GameplayTag", where);
    }
}

bool IsOfClass(const sdk::ue::UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

// The TagName member of a GameplayTag struct type, or null.
const sdk::ue::UProperty* NameField(sdk::ue::UStruct* type)
{
    if (!type || !sdk::engine::NameEquals(sdk::ue::NameOf(type), names::kGameplayTag)) {
        return nullptr;
    }
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(type, names::kTagName);
    if (!field || !IsOfClass(field, names::kNameProperty) ||
        static_cast<std::size_t>(sdk::ue::ElementSizeOf(field)) != sizeof(FName)) {
        return nullptr;
    }
    return field;
}

}

std::optional<FName> Read(const void* base, sdk::ue::UStruct* type)
{
    const sdk::ue::UProperty* field = base ? NameField(type) : nullptr;
    if (!field) {
        return std::nullopt;
    }
    return sdk::ue::Read<FName>(base, static_cast<std::size_t>(sdk::ue::OffsetOf(field)));
}

bool Set(sdk::call::Params& params, std::string_view param, FName tag)
{
    sdk::ue::UFunction* function = params.Function();
    if (!function) {
        return false;
    }
    const sdk::ue::UProperty* property = sdk::reflect::FindProperty(function, param);
    const sdk::ue::UProperty* field =
        property && IsOfClass(property, names::kStructProperty) ? NameField(sdk::ue::StructOf(property)) : nullptr;
    if (!field) {
        RefuseOnce(sdk::engine::ObjectName(function) + "." + std::string(param));
        return false;
    }
    const auto offset = static_cast<std::size_t>(sdk::ue::OffsetOf(property) + sdk::ue::OffsetOf(field));
    if (offset + sizeof(FName) > static_cast<std::size_t>(sdk::ue::ParmsSizeOf(function))) {
        return false;
    }
    std::memcpy(static_cast<std::byte*>(params.Data()) + offset, &tag, sizeof(tag));
    return true;
}

}
