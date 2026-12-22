#include "sdk/call.h"

#include "xt/core/log.h"
#include "sdk/engine.h"
#include "sdk/gamethread.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <atomic>
#include <cstring>
#include <format>
#include <set>
#include <string>

namespace tdgm::sdk::call {
namespace {

// Game thread only, after the first use of each function.
std::set<const ue::UFunction*> describedFunctions;
std::set<std::string> refusals;

void RefuseOnce(const std::string& message)
{
    if (refusals.insert(message).second) {
        xt::log::Error("{}", message);
    }
}

std::string FunctionName(const ue::UFunction* function)
{
    return engine::ObjectName(ue::OuterOf(function)) + "." + engine::ObjectName(function);
}

void DescribeOnce(const ue::UFunction* function)
{
    if (!describedFunctions.insert(function).second) {
        return;
    }
    xt::log::Info("call {} first use, parms size {}", FunctionName(function), ue::ParmsSizeOf(function));
    for (const ue::UField* field = ue::ChildrenOf(function); field; field = ue::NextOf(field)) {
        xt::log::Info("  param {} {} offset 0x{:X} size {}", engine::ObjectName(field),
                        engine::ObjectName(ue::ClassOf(field)), ue::OffsetOf(field), ue::ElementSizeOf(field));
    }
}

}

Params::Params(ue::UFunction* function) : function_(function)
{
    buffer_.resize(function ? ue::ParmsSizeOf(function) : 0);
}

const ue::UProperty* Params::Find(std::string_view name, std::string_view type, std::size_t size) const
{
    if (!function_) {
        return nullptr;
    }
    for (const ue::UField* field = ue::ChildrenOf(function_); field; field = ue::NextOf(field)) {
        if (!engine::NameEquals(ue::NameOf(field), name)) {
            continue;
        }
        const bool typeOk = engine::NameEquals(ue::NameOf(ue::ClassOf(field)), type);
        const auto offset = static_cast<std::size_t>(ue::OffsetOf(field));
        const auto elementSize = static_cast<std::size_t>(ue::ElementSizeOf(field));
        if (!typeOk || (size != kAnySize && elementSize != size) || offset + elementSize > buffer_.size()) {
            RefuseOnce(std::format("call {} param {} is {} size {}, expected {} size {}", FunctionName(function_), name,
                                   engine::ObjectName(ue::ClassOf(field)), elementSize, type, size));
            return nullptr;
        }
        return field;
    }
    RefuseOnce(std::format("call {} has no param {}", FunctionName(function_), name));
    return nullptr;
}

bool Params::SetBool(std::string_view name, bool value)
{
    const ue::UProperty* property = Find(name, names::kBoolProperty, 1);
    if (!property) {
        return false;
    }
    const ue::BoolMask mask = ue::BoolMaskOf(property);
    std::byte& target = buffer_[static_cast<std::size_t>(ue::OffsetOf(property)) + mask.byteOffset];
    target = (target & ~std::byte(mask.fieldMask)) | (value ? std::byte(mask.byteMask) : std::byte(0));
    return true;
}

bool Params::SetFloat(std::string_view name, float value)
{
    const ue::UProperty* property = Find(name, names::kFloatProperty, sizeof(value));
    if (property) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), &value, sizeof(value));
    }
    return property != nullptr;
}

bool Params::SetInt(std::string_view name, std::int32_t value)
{
    const ue::UProperty* property = Find(name, names::kIntProperty, sizeof(value));
    if (property) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), &value, sizeof(value));
    }
    return property != nullptr;
}

bool Params::SetText(std::string_view name, const void* text)
{
    const ue::UProperty* property = Find(name, names::kTextProperty, offsets::kTextSize);
    if (property && text) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), text, offsets::kTextSize);
    }
    return property && text;
}

bool Params::SetByte(std::string_view name, std::uint8_t value)
{
    const ue::UProperty* property = Find(name, names::kByteProperty, sizeof(value));
    if (property) {
        buffer_[static_cast<std::size_t>(ue::OffsetOf(property))] = std::byte(value);
    }
    return property != nullptr;
}

bool Params::SetUObject(std::string_view name, ue::UObject* value)
{
    const ue::UProperty* property = Find(name, names::kObjectProperty, sizeof(value));
    if (property) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), &value, sizeof(value));
    }
    return property != nullptr;
}

bool Params::SetName(std::string_view name, ue::FName value)
{
    const ue::UProperty* property = Find(name, names::kNameProperty, sizeof(value));
    if (property) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), &value, sizeof(value));
    }
    return property != nullptr;
}

std::optional<bool> Params::GetBool(std::string_view name) const
{
    const ue::UProperty* property = Find(name, names::kBoolProperty, 1);
    if (!property) {
        return std::nullopt;
    }
    const ue::BoolMask mask = ue::BoolMaskOf(property);
    const std::byte value = buffer_[static_cast<std::size_t>(ue::OffsetOf(property)) + mask.byteOffset];
    return (value & std::byte(mask.fieldMask)) != std::byte(0);
}

std::optional<float> Params::GetFloat(std::string_view name) const
{
    const ue::UProperty* property = Find(name, names::kFloatProperty, sizeof(float));
    return property ? std::optional(ue::Read<float>(buffer_.data(), static_cast<std::size_t>(ue::OffsetOf(property))))
                    : std::nullopt;
}

std::optional<std::int32_t> Params::GetInt(std::string_view name) const
{
    const ue::UProperty* property = Find(name, names::kIntProperty, sizeof(std::int32_t));
    return property ? std::optional(
                          ue::Read<std::int32_t>(buffer_.data(), static_cast<std::size_t>(ue::OffsetOf(property))))
                    : std::nullopt;
}

std::optional<std::uint8_t> Params::GetByte(std::string_view name) const
{
    const ue::UProperty* property = Find(name, names::kByteProperty, sizeof(std::uint8_t));
    return property ? std::optional(ue::Read<std::uint8_t>(buffer_.data(), static_cast<std::size_t>(ue::OffsetOf(property))))
                    : std::nullopt;
}

ue::UObject* Params::GetUObject(std::string_view name) const
{
    const ue::UProperty* property = Find(name, names::kObjectProperty, sizeof(ue::UObject*));
    return property ? ue::Read<ue::UObject*>(buffer_.data(), static_cast<std::size_t>(ue::OffsetOf(property)))
                    : nullptr;
}

const ue::UProperty* Params::FindStruct(std::string_view name, std::string_view structName, std::size_t size) const
{
    const ue::UProperty* property = Find(name, names::kStructProperty, size);
    const ue::UStruct* type = property ? ue::StructOf(property) : nullptr;
    if (property && (!type || !engine::NameEquals(ue::NameOf(type), structName))) {
        RefuseOnce(std::format("call {} param {} is struct {}, expected {}", FunctionName(function_), name,
                               engine::ObjectName(ue::StructOf(property)), structName));
        return nullptr;
    }
    return property;
}

bool Params::WriteStruct(std::string_view name, std::string_view structName, const void* value, std::size_t size)
{
    const ue::UProperty* property = FindStruct(name, structName, size);
    if (property) {
        std::memcpy(buffer_.data() + ue::OffsetOf(property), value, size);
    }
    return property != nullptr;
}

bool Params::ReadStruct(std::string_view name, std::string_view structName, void* value, std::size_t size) const
{
    const ue::UProperty* property = FindStruct(name, structName, size);
    if (property) {
        std::memcpy(value, buffer_.data() + ue::OffsetOf(property), size);
    }
    return property != nullptr;
}

const ue::UProperty* Params::FindArray(std::string_view name, std::string_view innerType, std::size_t innerSize) const
{
    const auto arraySize = static_cast<std::size_t>(offsets::kScriptArraySize);
    const ue::UProperty* property = Find(name, names::kArrayProperty, arraySize);
    const ue::UProperty* inner = property ? ue::InnerOf(property) : nullptr;
    if (property && (!engine::IsLive(inner) || !engine::NameEquals(ue::NameOf(ue::ClassOf(inner)), innerType) ||
                     static_cast<std::size_t>(ue::ElementSizeOf(inner)) != innerSize)) {
        RefuseOnce(std::format("call {} param {} is not an array of {} size {}", FunctionName(function_), name,
                               innerType, innerSize));
        return nullptr;
    }
    return property;
}

bool Params::SetVector(std::string_view name, const ue::FVector& value)
{
    return WriteStruct(name, names::kVector, &value, sizeof(value));
}

bool Params::SetRotator(std::string_view name, const ue::FRotator& value)
{
    return WriteStruct(name, names::kRotator, &value, sizeof(value));
}

std::optional<ue::FVector> Params::GetVector(std::string_view name) const
{
    ue::FVector value{};
    return ReadStruct(name, names::kVector, &value, sizeof(value)) ? std::optional(value) : std::nullopt;
}

std::optional<ue::FRotator> Params::GetRotator(std::string_view name) const
{
    ue::FRotator value{};
    return ReadStruct(name, names::kRotator, &value, sizeof(value)) ? std::optional(value) : std::nullopt;
}

std::optional<ue::FVector> Params::GetVector(std::string_view name, std::string_view structName,
                                             std::string_view member) const
{
    const ue::UProperty* property = Find(name, names::kStructProperty, kAnySize);
    const ue::UStruct* type = property ? ue::StructOf(property) : nullptr;
    if (!type || !engine::NameEquals(ue::NameOf(type), structName)) {
        RefuseOnce(std::format("call {} param {} is not a {}", FunctionName(function_), name, structName));
        return std::nullopt;
    }
    const ue::UProperty* field = reflect::FindProperty(const_cast<ue::UStruct*>(type), member);
    const ue::UStruct* fieldType = field ? ue::StructOf(field) : nullptr;
    // Hit results store points as Vector_NetQuantize, which is a Vector with the same three floats.
    const bool isVector = fieldType && ue::ElementSizeOf(field) == sizeof(ue::FVector) &&
                          engine::ObjectName(fieldType).starts_with(names::kVector);
    if (!isVector) {
        RefuseOnce(std::format("call {} param {} has no Vector {}", FunctionName(function_), name, member));
        return std::nullopt;
    }
    const auto offset = static_cast<std::size_t>(ue::OffsetOf(property) + ue::OffsetOf(field));
    if (offset + sizeof(ue::FVector) > buffer_.size()) {
        return std::nullopt;
    }
    return ue::Read<ue::FVector>(buffer_.data(), offset);
}

bool Invoke(ue::UObject* object, Params& params)
{
    if (!gamethread::IsGameThread()) {
        static std::atomic<bool> logged = false;
        if (!logged.exchange(true)) {
            xt::log::Error("call refused, not on the game thread");
        }
        return false;
    }
    const auto processEvent = engine::ProcessEvent();
    if (!object || !params.Function() || !processEvent) {
        return false;
    }
    DescribeOnce(params.Function());
    processEvent(object, params.Function(), params.Data());
    return true;
}

ue::UObject* CallGetter(ue::UObject* object, std::string_view function)
{
    if (!object) {
        return nullptr;
    }
    Params params(reflect::FindFunction(ue::ClassOf(object), function));
    if (!Invoke(object, params)) {
        return nullptr;
    }
    return params.GetUObject(names::kReturnValue);
}

}
