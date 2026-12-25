#include "sdk/reflect.h"

#include "sdk/engine.h"
#include "sdk/names.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <utility>

namespace tdgm::sdk::reflect {
namespace {

using Clock = std::chrono::steady_clock;

// A miss walks the whole object table, which costs milliseconds. Callers that retry every frame, such as a toggle
// waiting for the HUD to exist, would pay that each frame. So a miss is not searched again for a while.
constexpr auto kMissRetry = std::chrono::milliseconds(500);

// Each blueprint class that comes and goes leaves entries behind, so a field cache is emptied when it grows this big.
constexpr std::size_t kMaxCachedFields = 4096;

// A field lookup that was found before. The type may be a blueprint class that is unloaded, and a new object can
// take its address and its slot in the object table. So the names are kept to check a hit against.
struct CachedField {
    ue::FName typeName;
    ue::UField* field;
    ue::FName fieldName;
};

// Lets a lookup by type and string_view find a key that holds a std::string, without building one.
struct FieldKeyLess {
    using is_transparent = void;

    template <class A, class B>
    bool operator()(const A& a, const B& b) const
    {
        if (a.first != b.first) {
            return std::less<>{}(a.first, b.first);
        }
        return std::string_view(a.second) < std::string_view(b.second);
    }
};

using FieldCache = std::map<std::pair<const ue::UStruct*, std::string>, CachedField, FieldKeyLess>;

std::mutex lock;
// Only objects of class Class are matched, and those are native classes that live for the whole run.
std::map<std::string, ue::UClass*, std::less<>> classes;
std::map<std::string, Clock::time_point, std::less<>> classMisses;
FieldCache functions;
FieldCache properties;

std::mutex instanceLock;
std::map<const ue::UClass*, Clock::time_point> instanceMisses;

bool IsOfClassNamed(const ue::UObject* object, std::string_view className)
{
    const ue::UClass* type = ue::ClassOf(object);
    return type && engine::NameEquals(ue::NameOf(type), className);
}

ue::UField* FindField(ue::UStruct* type, std::string_view name, bool wantFunction)
{
    for (ue::UStruct* s = type; s; s = ue::SuperOf(s)) {
        for (ue::UField* field = ue::ChildrenOf(s); field; field = ue::NextOf(field)) {
            if (engine::NameEquals(ue::NameOf(field), name) &&
                IsOfClassNamed(field, names::kFunction) == wantFunction) {
                return field;
            }
        }
    }
    return nullptr;
}

bool SameName(ue::FName a, ue::FName b)
{
    return a.index == b.index && a.number == b.number;
}

bool BelongsTo(const ue::UField* field, const ue::UStruct* type)
{
    const ue::UObject* owner = ue::OuterOf(field);
    for (const ue::UStruct* s = type; s; s = ue::SuperOf(s)) {
        if (s == owner) {
            return true;
        }
    }
    return false;
}

// Each object is checked to be live before its name is read.
bool StillValid(const ue::UStruct* type, const CachedField& entry)
{
    return engine::IsLive(type) && SameName(ue::NameOf(type), entry.typeName) && engine::IsLive(entry.field) &&
           SameName(ue::NameOf(entry.field), entry.fieldName) && BelongsTo(entry.field, type);
}

ue::UField* FindCachedField(FieldCache& cache, ue::UStruct* type, std::string_view name, bool wantFunction)
{
    std::scoped_lock guard(lock);
    if (const auto it = cache.find(std::pair(static_cast<const ue::UStruct*>(type), name));
        it != cache.end() && StillValid(type, it->second)) {
        return it->second.field;
    }
    ue::UField* field = FindField(type, name, wantFunction);
    if (field) {
        if (cache.size() >= kMaxCachedFields) {
            cache.clear();
        }
        cache.insert_or_assign(std::pair(static_cast<const ue::UStruct*>(type), std::string(name)),
                               CachedField{ue::NameOf(type), field, ue::NameOf(field)});
    }
    return field;
}

}

ue::UClass* FindClass(std::string_view name)
{
    std::scoped_lock guard(lock);
    if (const auto it = classes.find(name); it != classes.end()) {
        return it->second;
    }
    const auto now = Clock::now();
    if (const auto it = classMisses.find(name); it != classMisses.end() && now < it->second) {
        return nullptr;
    }

    const std::int32_t count = engine::ObjectCount();
    for (std::int32_t i = 0; i < count; ++i) {
        ue::UObject* object = engine::ObjectAt(i);
        if (object && engine::NameEquals(ue::NameOf(object), name) && IsOfClassNamed(object, names::kClass)) {
            classes.emplace(std::string(name), object);
            return object;
        }
    }
    classMisses.insert_or_assign(std::string(name), now + kMissRetry);
    return nullptr;
}

ue::UFunction* FindFunction(ue::UClass* type, std::string_view name)
{
    return type ? FindCachedField(functions, type, name, true) : nullptr;
}

ue::UProperty* FindProperty(ue::UStruct* type, std::string_view name)
{
    return type ? FindCachedField(properties, type, name, false) : nullptr;
}

bool IsA(const ue::UObject* object, const ue::UClass* type)
{
    for (const ue::UStruct* s = ue::ClassOf(object); s; s = ue::SuperOf(s)) {
        if (s == type) {
            return true;
        }
    }
    return false;
}

ue::UObject* FindInstance(const ue::UClass* type)
{
    if (!type) {
        return nullptr;
    }
    const auto now = Clock::now();
    {
        std::scoped_lock guard(instanceLock);
        if (const auto it = instanceMisses.find(type); it != instanceMisses.end() && now < it->second) {
            return nullptr;
        }
    }
    const std::int32_t count = engine::ObjectCount();
    for (std::int32_t i = 0; i < count; ++i) {
        ue::UObject* object = engine::ObjectAt(i);
        if (object && IsA(object, type) && !engine::NameStartsWith(ue::NameOf(object), names::kDefaultPrefix)) {
            return object;
        }
    }
    std::scoped_lock guard(instanceLock);
    instanceMisses.insert_or_assign(type, now + kMissRetry);
    return nullptr;
}

ue::UObject* DefaultObject(const ue::UClass* type)
{
    if (!type) {
        return nullptr;
    }
    static std::map<const ue::UClass*, ue::UObject*> defaults;
    std::scoped_lock guard(lock);
    if (const auto it = defaults.find(type); it != defaults.end() && engine::IsLive(it->second)) {
        return it->second;
    }
    const std::int32_t count = engine::ObjectCount();
    for (std::int32_t i = 0; i < count; ++i) {
        ue::UObject* object = engine::ObjectAt(i);
        if (object && ue::ClassOf(object) == type && engine::NameStartsWith(ue::NameOf(object), names::kDefaultPrefix)) {
            defaults[type] = object;
            return object;
        }
    }
    return nullptr;
}

std::optional<std::uint8_t> EnumValue(const ue::UObject* enumObject, std::string_view entry)
{
    if (!enumObject) {
        return std::nullopt;
    }
    const std::int32_t count = ue::EnumCountOf(enumObject);
    for (std::int32_t i = 0; i < count; ++i) {
        const ue::EnumEntry item = ue::EnumEntryOf(enumObject, i);
        std::string name = engine::NameToString(item.name);
        if (const std::size_t scope = name.rfind("::"); scope != std::string::npos) {
            name.erase(0, scope + 2);
        }
        if (name.size() == entry.size() &&
            std::equal(name.begin(), name.end(), entry.begin(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            })) {
            return item.value;
        }
    }
    return std::nullopt;
}

}
