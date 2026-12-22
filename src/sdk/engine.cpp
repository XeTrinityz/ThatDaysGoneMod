#include "sdk/engine.h"

#include "xt/core/scan.h"
#include "sdk/names.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <format>
#include <map>
#include <mutex>
#include <vector>
#include <windows.h>

namespace tdgm::sdk::engine {
namespace {

const std::uint8_t* objectArray = nullptr;
// The GNames global. It holds a pointer to the chunk table, which the game allocates on first use.
const std::uint8_t* const* namesGlobal = nullptr;
std::uintptr_t processEventPattern = 0;
// Set by the selftest thread once the check passes, while the game thread may call through it.
std::atomic<ProcessEventFn> processEvent = nullptr;

const std::uint8_t* NameEntry(std::int32_t index)
{
    if (!namesGlobal || index < 0 || index >= offsets::kNameChunks * offsets::kNamesPerChunk) {
        return nullptr;
    }
    const auto* chunks = reinterpret_cast<const std::uint8_t* const*>(*namesGlobal);
    if (!chunks) {
        return nullptr;
    }
    const auto* entries = reinterpret_cast<const std::uint8_t* const*>(chunks[index / offsets::kNamesPerChunk]);
    if (!entries) {
        return nullptr;
    }
    return entries[index % offsets::kNamesPerChunk];
}

bool IsWide(const std::uint8_t* entry)
{
    return (ue::Read<std::int32_t>(entry, offsets::kNameEntryIndex) & 1) != 0;
}

std::string WideToUtf8(const wchar_t* text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) {
        return {};
    }
    std::string result(static_cast<std::size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
    return result;
}

std::string BaseName(const std::uint8_t* entry)
{
    const std::uint8_t* text = entry + offsets::kNameEntryText;
    if (IsWide(entry)) {
        return WideToUtf8(reinterpret_cast<const wchar_t*>(text));
    }
    return reinterpret_cast<const char*>(text);
}

}

Resolved Resolve(const offsets::Pattern& pattern)
{
    static std::mutex lock;
    static std::map<const offsets::Pattern*, Resolved> resolved;

    std::scoped_lock guard(lock);
    if (const auto it = resolved.find(&pattern); it != resolved.end()) {
        return it->second;
    }
    Resolved result{};
    if (const auto hit = xt::scan::Find(pattern.bytes, &result.matches)) {
        result.address = pattern.dispOffset == offsets::kFunctionStart
                             ? *hit
                             : xt::scan::Rip(*hit, pattern.dispOffset, pattern.length);
    }
    resolved.emplace(&pattern, result);
    return result;
}

bool Init()
{
    objectArray = reinterpret_cast<const std::uint8_t*>(Resolve(offsets::kGUObjectArray).address);
    namesGlobal = reinterpret_cast<const std::uint8_t* const*>(Resolve(offsets::kGNames).address);
    processEventPattern = Resolve(offsets::kProcessEvent).address;
    return Ready();
}

bool Ready()
{
    return objectArray && namesGlobal && processEventPattern != 0;
}

std::int32_t ObjectCount()
{
    return objectArray ? ue::Read<std::int32_t>(objectArray, offsets::kObjectArrayNum) : 0;
}

ue::UObject* ObjectAt(std::int32_t index)
{
    if (index < 0 || index >= ObjectCount()) {
        return nullptr;
    }
    const auto* items = ue::Read<const std::uint8_t*>(objectArray, offsets::kObjectArrayObjects);
    if (!items) {
        return nullptr;
    }
    const std::uint8_t* item = items + static_cast<std::size_t>(index) * offsets::kObjectItemSize;
    if (ue::Read<std::int32_t>(item, offsets::kObjectItemFlags) & offsets::kObjectItemUnreachable) {
        return nullptr;
    }
    return ue::Read<ue::UObject*>(item, offsets::kObjectItemObject);
}

bool IsLive(const ue::UObject* object)
{
    return object && ObjectAt(ue::InternalIndexOf(object)) == object;
}

std::string NameToString(ue::FName name)
{
    const std::uint8_t* entry = NameEntry(name.index);
    if (!entry) {
        return std::format("<bad name {}>", name.index);
    }
    std::string text = BaseName(entry);
    if (name.number > 0) {
        text += std::format("_{}", name.number - 1);
    }
    return text;
}

std::optional<ue::FName> FindName(std::string_view text)
{
    for (std::int32_t chunk = 0; chunk < offsets::kNameChunks; ++chunk) {
        // Chunks fill in order, so the first missing one ends the table.
        if (!NameEntry(chunk * offsets::kNamesPerChunk)) {
            break;
        }
        for (std::int32_t slot = 0; slot < offsets::kNamesPerChunk; ++slot) {
            const ue::FName name{chunk * offsets::kNamesPerChunk + slot, 0};
            if (NameEntry(name.index) && NameEquals(name, text)) {
                return name;
            }
        }
    }
    return std::nullopt;
}

bool NameEquals(ue::FName name, std::string_view text)
{
    if (name.number != 0) {
        const std::string full = NameToString(name);
        return std::equal(full.begin(), full.end(), text.begin(), text.end(), [](char x, char y) {
            return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
        });
    }
    const std::uint8_t* entry = NameEntry(name.index);
    if (!entry) {
        return false;
    }
    const bool wide = IsWide(entry);
    const auto* narrowText = reinterpret_cast<const unsigned char*>(entry + offsets::kNameEntryText);
    const auto* wideText = reinterpret_cast<const wchar_t*>(entry + offsets::kNameEntryText);
    // FNames compare without case, like the engine does. The table keeps whichever casing was registered first.
    const auto fold = [](unsigned c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const unsigned actual = wide ? static_cast<unsigned>(wideText[i]) : static_cast<unsigned>(narrowText[i]);
        const unsigned expected = i < text.size() ? static_cast<unsigned char>(text[i]) : 0u;
        if (fold(actual) != fold(expected)) {
            return false;
        }
    }
    return true;
}

bool NameStartsWith(ue::FName name, std::string_view prefix)
{
    return NameToString(name).starts_with(prefix);
}

std::string ObjectName(const ue::UObject* object)
{
    return object ? NameToString(ue::NameOf(object)) : std::string(names::kNone);
}

std::string FullName(const ue::UObject* object)
{
    if (!object) {
        return std::string(names::kNone);
    }
    std::vector<const ue::UObject*> chain;
    for (const ue::UObject* o = object; o && chain.size() < 32; o = ue::OuterOf(o)) {
        chain.push_back(o);
    }
    std::string path;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        if (!path.empty()) {
            path += '.';
        }
        path += ObjectName(*it);
    }
    return ObjectName(ue::ClassOf(object)) + ' ' + path;
}

ProcessEventFn ProcessEvent()
{
    return processEvent;
}

ProcessEventCheck CheckProcessEvent(const ue::UObject* live)
{
    ProcessEventCheck check{processEventPattern, ue::VtableSlot(live, offsets::kProcessEventSlot)};
    const bool match = check.pattern && check.slot == check.pattern;
    processEvent = match ? reinterpret_cast<ProcessEventFn>(check.pattern) : nullptr;
    return check;
}

}
