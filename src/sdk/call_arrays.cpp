#include "sdk/call.h"

#include "xt/core/log.h"
#include "sdk/engine.h"
#include "sdk/names.h"

#include <cstring>
#include <limits>

#include <windows.h>

namespace tdgm::sdk::call {
namespace {

// Far above any string a game function returns. A longer header is taken as a bad read.
constexpr std::int32_t kMaxStringLength = 0x10000;
// An FString is a TArray of characters, so both share this header size.
constexpr auto kArraySize = static_cast<std::size_t>(offsets::kScriptArraySize);

// The count of an FString takes in the closing zero.
std::string Utf8(const wchar_t* chars, std::int32_t count)
{
    const int length = count > 0 && chars[count - 1] == L'\0' ? count - 1 : count;
    if (length <= 0) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, chars, length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, chars, length, text.data(), size, nullptr, nullptr);
    return text;
}

// Without FMemory::Free the buffer is left to leak, which is safer than handing it to any other allocator.
void EngineFree(void* buffer)
{
    using FreeFn = void (*)(void*);
    const std::uintptr_t address = engine::Resolve(offsets::kFMemoryFree).address;
    if (!address) {
        // Game thread only.
        static bool logged = false;
        if (!logged) {
            logged = true;
            xt::log::Error("call {} MISSING, returned strings are not freed", offsets::kFMemoryFree.name);
        }
        return;
    }
    reinterpret_cast<FreeFn>(address)(buffer);
}

}

std::optional<std::string> Params::GetString(std::string_view name)
{
    const ue::UProperty* property = Find(name, names::kStrProperty, kArraySize);
    if (!property) {
        return std::nullopt;
    }
    std::byte* header = buffer_.data() + ue::OffsetOf(property);
    auto* chars = ue::Read<wchar_t*>(header, offsets::kScriptArrayData);
    const auto count = ue::Read<std::int32_t>(header, offsets::kScriptArrayNum);
    const auto capacity = ue::Read<std::int32_t>(header, offsets::kScriptArrayMax);
    // A header that does not add up was not written by the engine, so its pointer is never freed.
    if (count < 0 || count > capacity || capacity > kMaxStringLength || (capacity > 0 && !chars)) {
        return std::nullopt;
    }
    std::string text = Utf8(chars, count);
    if (chars) {
        EngineFree(chars);
    }
    std::memset(header, 0, kArraySize);
    return text;
}

bool Params::WriteArray(const ue::UProperty* property, const void* data, std::size_t count)
{
    struct Array {
        const void* data;
        std::int32_t num;
        std::int32_t max;
    };
    static_assert(sizeof(Array) == kArraySize && offsetof(Array, data) == offsets::kScriptArrayData &&
                  offsetof(Array, num) == offsets::kScriptArrayNum && offsetof(Array, max) == offsets::kScriptArrayMax);
    if (!property || count > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        return false;
    }
    const auto num = static_cast<std::int32_t>(count);
    const Array array{data, num, num};
    std::memcpy(buffer_.data() + ue::OffsetOf(property), &array, sizeof(array));
    return true;
}

bool Params::SetObjectArray(std::string_view name, std::span<ue::UObject* const> objects)
{
    return WriteArray(Find(name, names::kArrayProperty, kArraySize), objects.data(), objects.size());
}

bool Params::SetNameArray(std::string_view name, std::span<const ue::FName> values)
{
    return WriteArray(FindArray(name, names::kNameProperty, sizeof(ue::FName)), values.data(), values.size());
}

bool Params::SetByteArray(std::string_view name, std::span<const std::uint8_t> bytes)
{
    return WriteArray(FindArray(name, names::kByteProperty, sizeof(std::uint8_t)), bytes.data(), bytes.size());
}

}
