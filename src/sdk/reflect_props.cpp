#include "sdk/reflect.h"

#include "sdk/engine.h"
#include "sdk/names.h"

#include <cstring>

namespace tdgm::sdk::reflect {
namespace {

using Path = std::span<const std::string_view>;

bool IsPropertyOf(const ue::UProperty* field, std::string_view propertyClass)
{
    return field && engine::NameEquals(ue::NameOf(ue::ClassOf(field)), propertyClass);
}

// The last property on the path and its offset from the start of an object of the type.
struct PathHit {
    const ue::UProperty* field;
    std::size_t offset;
};

std::optional<PathHit> WalkPath(ue::UStruct* type, Path path, std::string_view propertyClass)
{
    std::size_t offset = 0;
    for (std::size_t i = 0; type && i < path.size(); ++i) {
        const ue::UProperty* field = FindProperty(type, path[i]);
        if (!field) {
            return std::nullopt;
        }
        offset += static_cast<std::size_t>(ue::OffsetOf(field));
        if (i + 1 == path.size()) {
            return IsPropertyOf(field, propertyClass) ? std::optional(PathHit{field, offset}) : std::nullopt;
        }
        type = IsPropertyOf(field, names::kStructProperty) ? ue::StructOf(field) : nullptr;
    }
    return std::nullopt;
}

template <class T>
std::optional<T> ReadAt(const ue::UObject* object, Path path, std::string_view type)
{
    const auto offset = object ? PathOffset(ue::ClassOf(object), path, type) : std::nullopt;
    return offset ? std::optional(ue::Read<T>(object, *offset)) : std::nullopt;
}

template <class T>
bool WriteAt(ue::UObject* object, Path path, std::string_view type, T value)
{
    const auto offset = object ? PathOffset(ue::ClassOf(object), path, type) : std::nullopt;
    if (!offset) {
        return false;
    }
    std::memcpy(reinterpret_cast<std::byte*>(object) + *offset, &value, sizeof(value));
    return true;
}

}

ue::UObject* ReadObject(const ue::UObject* object, std::string_view property)
{
    if (!object) {
        return nullptr;
    }
    const ue::UProperty* field = FindProperty(ue::ClassOf(object), property);
    if (!field) {
        return nullptr;
    }
    const auto offset = static_cast<std::size_t>(ue::OffsetOf(field));
    const ue::FName type = ue::NameOf(ue::ClassOf(field));
    if (engine::NameEquals(type, names::kObjectProperty)) {
        return ue::Read<ue::UObject*>(object, offset);
    }
    if (engine::NameEquals(type, names::kWeakObjectProperty)) {
        return engine::ObjectAt(ue::Read<std::int32_t>(object, offset + offsets::kWeakObjectIndex));
    }
    return nullptr;
}

std::optional<std::size_t> PathOffset(ue::UStruct* type, Path path, std::string_view propertyClass)
{
    const auto hit = WalkPath(type, path, propertyClass);
    return hit ? std::optional(hit->offset) : std::nullopt;
}

bool BoolPath::Read(const void* base) const
{
    return (ue::Read<std::uint8_t>(base, offset) & fieldMask) != 0;
}

// Bitfield bools share a byte, so only this bool's bit is changed, as the engine does.
void BoolPath::Write(void* base, bool value) const
{
    auto* byte = static_cast<std::uint8_t*>(base) + offset;
    *byte = static_cast<std::uint8_t>((*byte & ~fieldMask) | (value ? byteMask : 0));
}

std::optional<BoolPath> FindBoolPath(ue::UStruct* type, Path path)
{
    const auto hit = WalkPath(type, path, names::kBoolProperty);
    if (!hit) {
        return std::nullopt;
    }
    const ue::BoolMask mask = ue::BoolMaskOf(hit->field);
    return BoolPath{hit->offset + mask.byteOffset, mask.byteMask, mask.fieldMask};
}

std::optional<bool> ReadBool(const ue::UObject* object, std::string_view property)
{
    return ReadBool(object, Path(&property, 1));
}

std::optional<bool> ReadBool(const ue::UObject* object, Path path)
{
    const auto flag = object ? FindBoolPath(ue::ClassOf(object), path) : std::nullopt;
    return flag ? std::optional(flag->Read(object)) : std::nullopt;
}

bool WriteBool(ue::UObject* object, std::string_view property, bool value)
{
    return WriteBool(object, Path(&property, 1), value);
}

bool WriteBool(ue::UObject* object, Path path, bool value)
{
    const auto flag = object ? FindBoolPath(ue::ClassOf(object), path) : std::nullopt;
    if (!flag) {
        return false;
    }
    flag->Write(object, value);
    return true;
}

std::optional<ArrayView> ReadArray(const ue::UObject* object, std::string_view property)
{
    return object ? ReadArray(object, ue::ClassOf(object), property) : std::nullopt;
}

std::optional<ArrayView> ReadArray(const void* base, ue::UStruct* type, std::string_view property)
{
    const ue::UProperty* field = base ? FindProperty(type, property) : nullptr;
    const ue::UProperty* inner = IsPropertyOf(field, names::kArrayProperty) ? ue::InnerOf(field) : nullptr;
    if (!engine::IsLive(inner)) {
        return std::nullopt;
    }
    const auto* header = static_cast<const std::byte*>(base) + ue::OffsetOf(field);
    ArrayView view;
    view.data = ue::Read<const std::byte*>(header, offsets::kScriptArrayData);
    view.count = ue::Read<std::int32_t>(header, offsets::kScriptArrayNum);
    view.elementSize = ue::ElementSizeOf(inner);
    const auto capacity = ue::Read<std::int32_t>(header, offsets::kScriptArrayMax);
    if (view.count < 0 || view.count > capacity || (view.count > 0 && !view.data) || view.elementSize <= 0) {
        return std::nullopt;
    }
    if (IsPropertyOf(inner, names::kStructProperty)) {
        view.elementType = ue::StructOf(inner);
    }
    view.holdsObjects = IsPropertyOf(inner, names::kObjectProperty) &&
                        static_cast<std::size_t>(view.elementSize) == sizeof(ue::UObject*);
    return view;
}

std::optional<float> ReadFloat(const ue::UObject* object, std::string_view property)
{
    return ReadAt<float>(object, Path(&property, 1), names::kFloatProperty);
}

std::optional<float> ReadFloat(const ue::UObject* object, Path path)
{
    return ReadAt<float>(object, path, names::kFloatProperty);
}

bool WriteFloat(ue::UObject* object, std::string_view property, float value)
{
    return WriteAt(object, Path(&property, 1), names::kFloatProperty, value);
}

bool WriteFloat(ue::UObject* object, Path path, float value)
{
    return WriteAt(object, path, names::kFloatProperty, value);
}

std::optional<std::int32_t> ReadInt(const ue::UObject* object, std::string_view property)
{
    return ReadAt<std::int32_t>(object, Path(&property, 1), names::kIntProperty);
}

std::optional<std::int32_t> ReadInt(const ue::UObject* object, Path path)
{
    return ReadAt<std::int32_t>(object, path, names::kIntProperty);
}

bool WriteInt(ue::UObject* object, std::string_view property, std::int32_t value)
{
    return WriteAt(object, Path(&property, 1), names::kIntProperty, value);
}

bool WriteInt(ue::UObject* object, Path path, std::int32_t value)
{
    return WriteAt(object, path, names::kIntProperty, value);
}

}
