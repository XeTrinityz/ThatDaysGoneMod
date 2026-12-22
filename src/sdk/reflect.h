#pragma once

#include "sdk/ue.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace tdgm::sdk::reflect {

// Every lookup returns null on a miss. Hits for classes, functions and properties are cached. A class or instance
// that was just missed is not searched again for half a second, because each search walks the whole object table.
ue::UClass* FindClass(std::string_view name);
ue::UFunction* FindFunction(ue::UClass* type, std::string_view name);
ue::UProperty* FindProperty(ue::UStruct* type, std::string_view name);

bool IsA(const ue::UObject* object, const ue::UClass* type);

// Reads an object or weak object property of the object by name. Null when it has no such property. A weak
// pointer is followed through its object index without checking the serial number, so it is only fit for
// comparing against a known live object.
ue::UObject* ReadObject(const ue::UObject* object, std::string_view property);

// The offset of a property from the start of an object of the type, through nested struct properties, for example
// {"WeaponConfig", "SoundData", "FireSoundAIVolume"}. Empty unless every step is found and the last one is of
// propertyClass.
std::optional<std::size_t> PathOffset(ue::UStruct* type, std::span<const std::string_view> path,
                                      std::string_view propertyClass);

// A bool property found by struct path, as for PathOffset. Bitfield bools share a byte, so only this bool's bit is
// read or changed, as the engine does.
struct BoolPath {
    // From the start of an object of the type to the byte that holds the bit.
    std::size_t offset = 0;
    std::uint8_t byteMask = 0;
    std::uint8_t fieldMask = 0;

    bool Read(const void* base) const;
    void Write(void* base, bool value) const;
};
std::optional<BoolPath> FindBoolPath(ue::UStruct* type, std::span<const std::string_view> path);

// Reads or writes a bool property of the object by name or by struct path. Empty, or false, when it has no such bool.
std::optional<bool> ReadBool(const ue::UObject* object, std::string_view property);
std::optional<bool> ReadBool(const ue::UObject* object, std::span<const std::string_view> path);
bool WriteBool(ue::UObject* object, std::string_view property, bool value);
bool WriteBool(ue::UObject* object, std::span<const std::string_view> path, bool value);

// Reads or writes a property of the object by name or by struct path. Empty, or false, when it has no such property
// of that type.
std::optional<float> ReadFloat(const ue::UObject* object, std::string_view property);
std::optional<float> ReadFloat(const ue::UObject* object, std::span<const std::string_view> path);
bool WriteFloat(ue::UObject* object, std::string_view property, float value);
bool WriteFloat(ue::UObject* object, std::span<const std::string_view> path, float value);
std::optional<std::int32_t> ReadInt(const ue::UObject* object, std::string_view property);
std::optional<std::int32_t> ReadInt(const ue::UObject* object, std::span<const std::string_view> path);
bool WriteInt(ue::UObject* object, std::string_view property, std::int32_t value);
bool WriteInt(ue::UObject* object, std::span<const std::string_view> path, std::int32_t value);

// A TArray read in place. It is only good until the game changes the array, so use it within one tick.
struct ArrayView {
    const std::byte* data = nullptr;
    std::int32_t count = 0;
    std::int32_t elementSize = 0;
    // The element struct when the array holds structs, else null.
    ue::UStruct* elementType = nullptr;
    bool holdsObjects = false;

    // Null when the index is out of range.
    const std::byte* At(std::int32_t index) const
    {
        return index >= 0 && index < count
                   ? data + static_cast<std::size_t>(index) * static_cast<std::size_t>(elementSize)
                   : nullptr;
    }

    // Null when the index is out of range or the array does not hold object pointers.
    ue::UObject* ObjectAt(std::int32_t index) const
    {
        const std::byte* element = holdsObjects ? At(index) : nullptr;
        return element ? ue::Read<ue::UObject*>(element, 0) : nullptr;
    }
};

// Reads a TArray property of the object by name. The second form reads one from a struct of the given type at base,
// such as an element of another array. Empty when there is no such array or its header does not add up.
std::optional<ArrayView> ReadArray(const ue::UObject* object, std::string_view property);
std::optional<ArrayView> ReadArray(const void* base, ue::UStruct* type, std::string_view property);

// The class default object, used to call static functions. Cached.
ue::UObject* DefaultObject(const ue::UClass* type);

// The value of an enum entry by name. A scoped name such as EType::Entry matches Entry.
std::optional<std::uint8_t> EnumValue(const ue::UObject* enumObject, std::string_view entry);

// The first live instance that is not a class default object. A miss holds for half a second, as for FindClass.
ue::UObject* FindInstance(const ue::UClass* type);

}
