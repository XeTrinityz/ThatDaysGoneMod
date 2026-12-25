#pragma once

#include "sdk/offsets.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

// UE 4.11 objects are opaque here. Every field is read at an offset from offsets.h.
namespace tdgm::sdk::ue {

struct UObject;
using UField = UObject;
using UStruct = UObject;
using UClass = UObject;
using UFunction = UObject;
using UProperty = UObject;

struct FName {
    std::int32_t index;
    std::int32_t number;
};
static_assert(sizeof(FName) == 8);

struct FVector {
    float x;
    float y;
    float z;
};
static_assert(sizeof(FVector) == 12);

// Degrees.
struct FRotator {
    float pitch;
    float yaw;
    float roll;
};
static_assert(sizeof(FRotator) == 12);

template <class T>
T Read(const void* base, std::size_t offset)
{
    T value;
    std::memcpy(&value, static_cast<const std::byte*>(base) + offset, sizeof(T));
    return value;
}

inline std::int32_t InternalIndexOf(const UObject* object)
{
    return Read<std::int32_t>(object, offsets::kObjectInternalIndex);
}

inline UClass* ClassOf(const UObject* object)
{
    return Read<UClass*>(object, offsets::kObjectClass);
}

inline FName NameOf(const UObject* object)
{
    return Read<FName>(object, offsets::kObjectName);
}

inline UObject* OuterOf(const UObject* object)
{
    return Read<UObject*>(object, offsets::kObjectOuter);
}

inline UField* NextOf(const UField* field)
{
    return Read<UField*>(field, offsets::kFieldNext);
}

inline UStruct* SuperOf(const UStruct* type)
{
    return Read<UStruct*>(type, offsets::kStructSuper);
}

inline UField* ChildrenOf(const UStruct* type)
{
    return Read<UField*>(type, offsets::kStructChildren);
}

inline std::int32_t ArrayDimOf(const UProperty* property)
{
    return Read<std::int32_t>(property, offsets::kPropertyArrayDim);
}

inline std::int32_t ElementSizeOf(const UProperty* property)
{
    return Read<std::int32_t>(property, offsets::kPropertyElementSize);
}

inline std::uint64_t PropertyFlagsOf(const UProperty* property)
{
    return Read<std::uint64_t>(property, offsets::kPropertyFlags);
}

inline std::int32_t OffsetOf(const UProperty* property)
{
    return Read<std::int32_t>(property, offsets::kPropertyOffset);
}

struct BoolMask {
    std::uint8_t fieldSize;
    std::uint8_t byteOffset;
    std::uint8_t byteMask;
    std::uint8_t fieldMask;
};

inline BoolMask BoolMaskOf(const UProperty* property)
{
    return {Read<std::uint8_t>(property, offsets::kBoolFieldSize), Read<std::uint8_t>(property, offsets::kBoolByteOffset),
            Read<std::uint8_t>(property, offsets::kBoolByteMask), Read<std::uint8_t>(property, offsets::kBoolFieldMask)};
}

inline std::int32_t PropertiesSizeOf(const UStruct* type)
{
    return Read<std::int32_t>(type, offsets::kStructPropertiesSize);
}

inline UStruct* StructOf(const UProperty* structProperty)
{
    return Read<UStruct*>(structProperty, offsets::kStructPropertyStruct);
}

inline UProperty* InnerOf(const UProperty* arrayProperty)
{
    return Read<UProperty*>(arrayProperty, offsets::kArrayPropertyInner);
}

inline UObject* EnumOf(const UProperty* byteProperty)
{
    return Read<UObject*>(byteProperty, offsets::kByteEnum);
}

struct EnumEntry {
    FName name;
    std::uint8_t value;
};

inline std::int32_t EnumCountOf(const UObject* enumObject)
{
    return Read<std::int32_t>(enumObject, offsets::kEnumNames + sizeof(void*));
}

inline EnumEntry EnumEntryOf(const UObject* enumObject, std::int32_t index)
{
    const auto* entries = Read<const std::byte*>(enumObject, offsets::kEnumNames);
    if (!entries) {
        return {};
    }
    const std::byte* entry = entries + static_cast<std::size_t>(index) * offsets::kEnumEntrySize;
    return {Read<FName>(entry, offsets::kEnumEntryName), Read<std::uint8_t>(entry, offsets::kEnumEntryValue)};
}

inline std::uint32_t FunctionFlagsOf(const UFunction* function)
{
    return Read<std::uint32_t>(function, offsets::kFunctionFlags);
}

inline std::uint16_t ParmsSizeOf(const UFunction* function)
{
    return Read<std::uint16_t>(function, offsets::kFunctionParmsSize);
}

inline std::uintptr_t NativeFuncOf(const UFunction* function)
{
    return Read<std::uintptr_t>(function, offsets::kFunctionFunc);
}

inline std::uintptr_t VtableSlot(const UObject* object, std::size_t slot)
{
    return Read<const std::uintptr_t*>(object, 0)[slot];
}

}
