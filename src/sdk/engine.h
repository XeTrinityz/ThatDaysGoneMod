#pragma once

#include "sdk/offsets.h"
#include "sdk/ue.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tdgm::sdk::engine {

struct Resolved {
    std::uintptr_t address = 0;
    int matches = 0;
};

// Scans for the pattern and follows its RIP-relative operand if it has one. The result is kept, because a
// detour later patches the bytes a function pattern matches. Resolve a hooked function before hooking it.
Resolved Resolve(const offsets::Pattern& pattern);

// Finds GUObjectArray, GNames and ProcessEvent. False when any of them is missing.
bool Init();
bool Ready();

std::int32_t ObjectCount();

// Null for an empty slot or an object waiting for garbage collection.
ue::UObject* ObjectAt(std::int32_t index);

// True while the object still sits in its own slot of the object table.
bool IsLive(const ue::UObject* object);

std::string NameToString(ue::FName name);
bool NameEquals(ue::FName name, std::string_view text);
bool NameStartsWith(ue::FName name, std::string_view prefix);
// The FName whose text matches, compared without case. Empty when the table does not hold it. It walks the name
// table, so callers keep the result.
std::optional<ue::FName> FindName(std::string_view text);

std::string ObjectName(const ue::UObject* object);

// Class name, a space, then the outer chain joined with dots. For example "Class /Script/CoreUObject.Object".
std::string FullName(const ue::UObject* object);

using ProcessEventFn = void (*)(ue::UObject* object, ue::UFunction* function, void* parms);

// Null until CheckProcessEvent finds that the pattern and the vtable slot agree.
ProcessEventFn ProcessEvent();

struct ProcessEventCheck {
    std::uintptr_t pattern = 0;
    std::uintptr_t slot = 0;
};

// Compares the pattern with the vtable slot of a live object. When they differ there is no telling which one is
// wrong, so ProcessEvent stays null and nothing calls or hooks either address.
ProcessEventCheck CheckProcessEvent(const ue::UObject* live);

}
