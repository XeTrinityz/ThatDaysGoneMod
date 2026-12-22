#pragma once

#include "sdk/ue.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tdgm::sdk::call {

// A zeroed parameter buffer of ParmsSize bytes. Each parameter is read and written by name at its reflected
// offset. A name, type or size that does not match is refused and logged once.
class Params {
public:
    explicit Params(ue::UFunction* function);

    ue::UFunction* Function() const { return function_; }
    void* Data() { return buffer_.data(); }

    bool SetBool(std::string_view name, bool value);
    bool SetFloat(std::string_view name, float value);
    bool SetInt(std::string_view name, std::int32_t value);
    bool SetByte(std::string_view name, std::uint8_t value);
    bool SetUObject(std::string_view name, ue::UObject* value);
    bool SetName(std::string_view name, ue::FName value);
    bool SetVector(std::string_view name, const ue::FVector& value);
    bool SetRotator(std::string_view name, const ue::FRotator& value);
    // A TArray of object pointers that borrows the span. The span must outlive the call.
    bool SetObjectArray(std::string_view name, std::span<ue::UObject* const> objects);
    // A TArray of bytes, such as enum values, that borrows the span. The span must outlive the call. Refused unless
    // the parameter is an array of ByteProperty.
    bool SetByteArray(std::string_view name, std::span<const std::uint8_t> bytes);
    // A TArray of FNames that borrows the span. The span must outlive the call.
    bool SetNameArray(std::string_view name, std::span<const ue::FName> values);
    // An FText parameter that borrows the game's text, which must outlive the call. ProcessEvent copies parameters
    // bitwise and never destroys them.
    bool SetText(std::string_view name, const void* text);

    std::optional<bool> GetBool(std::string_view name) const;
    std::optional<float> GetFloat(std::string_view name) const;
    std::optional<std::int32_t> GetInt(std::string_view name) const;
    std::optional<std::uint8_t> GetByte(std::string_view name) const;
    ue::UObject* GetUObject(std::string_view name) const;
    std::optional<ue::FVector> GetVector(std::string_view name) const;
    std::optional<ue::FRotator> GetRotator(std::string_view name) const;
    // An FString parameter as UTF-8. Its buffer was allocated by the engine, so it is freed here and the parameter
    // cleared. A second read gives an empty string. Empty when the parameter is missing or its header does not add up.
    std::optional<std::string> GetString(std::string_view name);
    // An FVector member of a struct parameter, such as ImpactPoint of a HitResult.
    std::optional<ue::FVector> GetVector(std::string_view name, std::string_view structName,
                                         std::string_view member) const;

private:
    // Find takes it in place of a size when any size will do, as for a large struct read one member at a time.
    static constexpr std::size_t kAnySize = 0;
    const ue::UProperty* Find(std::string_view name, std::string_view type, std::size_t size) const;
    // A struct parameter whose reflected struct has this name, such as Vector.
    const ue::UProperty* FindStruct(std::string_view name, std::string_view structName, std::size_t size) const;
    bool WriteStruct(std::string_view name, std::string_view structName, const void* value, std::size_t size);
    bool ReadStruct(std::string_view name, std::string_view structName, void* value, std::size_t size) const;
    // An array parameter whose inner property is of innerType and innerSize bytes.
    const ue::UProperty* FindArray(std::string_view name, std::string_view innerType, std::size_t innerSize) const;
    // Points the array parameter at count elements the caller owns.
    bool WriteArray(const ue::UProperty* property, const void* data, std::size_t count);

    ue::UFunction* function_;
    std::vector<std::byte> buffer_;
};

// Calls the function on the object through ProcessEvent. Game thread only. False when either is null or the
// caller is not on the game thread.
bool Invoke(ue::UObject* object, Params& params);

// Finds a function on the object's class, calls it with no arguments and returns its ReturnValue object.
ue::UObject* CallGetter(ue::UObject* object, std::string_view function);

}
