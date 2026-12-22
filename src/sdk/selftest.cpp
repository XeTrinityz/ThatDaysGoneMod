#include "sdk/selftest.h"

#include "xt/core/guard.h"
#include "xt/core/log.h"
#include "xt/core/scan.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"
#include "sdk/selftest_layout.h"
#include "sdk/symbols.h"

#include <span>
#include <string>
#include <string_view>

namespace tdgm::sdk::selftest {
namespace {

namespace log = xt::log;
using selftest_layout::PassFail;
using selftest_layout::PropertyClassName;
using symbols::Member;

constexpr int kFirstObjects = 10;

int failures = 0;

void Expect(bool ok)
{
    if (!ok) {
        ++failures;
    }
}

std::uintptr_t Rva(std::uintptr_t address)
{
    return address ? address - xt::scan::ImageBase() : 0;
}

void Patterns()
{
    for (const offsets::Pattern* pattern : offsets::kAllPatterns) {
        const engine::Resolved resolved = engine::Resolve(*pattern);
        if (resolved.address) {
            log::Info("pattern {} OK 0x{:X}", pattern->name, Rva(resolved.address));
        } else {
            log::Error("pattern {} MISSING ({} matches)", pattern->name, resolved.matches);
            ++failures;
        }
    }
}

void Names()
{
    const std::string none = engine::NameToString({0, 0});
    const bool ok = none == names::kNone;
    log::Info("name 0 is \"{}\" {}", none, PassFail(ok));
    Expect(ok);
}

void Objects()
{
    const std::int32_t count = engine::ObjectCount();
    log::Info("objects {}", count);
    Expect(count > 0);
    for (std::int32_t i = 0; i < kFirstObjects && i < count; ++i) {
        const ue::UObject* object = engine::ObjectAt(i);
        log::Info("object {} {}", i, object ? engine::FullName(object) : std::string("empty"));
    }
}

void ProcessEvent()
{
    const ue::UObject* live = reflect::FindClass(names::kObject);
    if (!live) {
        log::Error("ProcessEvent check has no live object");
        ++failures;
        return;
    }
    const engine::ProcessEventCheck check = engine::CheckProcessEvent(live);
    const bool ok = check.pattern && check.pattern == check.slot;
    log::Info("ProcessEvent pattern 0x{:X} vtable slot {} 0x{:X} {}", Rva(check.pattern), offsets::kProcessEventSlot,
              Rva(check.slot), ok ? "OK" : "MISMATCH, game features are off");
    Expect(ok);
}

void GameThread()
{
    const auto* id = reinterpret_cast<const std::uint32_t*>(engine::Resolve(offsets::kGGameThreadId).address);
    if (!id) {
        // Patterns has counted the miss.
        return;
    }
    log::Info("GGameThreadId {} {}", *id, PassFail(*id != 0));
    Expect(*id != 0);
}

void DumpFunction(const Member& entry)
{
    ue::UClass* type = reflect::FindClass(entry.type);
    ue::UFunction* function = reflect::FindFunction(type, entry.name);
    if (!function) {
        log::Error("function {}.{} MISSING", entry.type, entry.name);
        ++failures;
        return;
    }

    const std::uint16_t parmsSize = ue::ParmsSizeOf(function);
    log::Info("function {}.{} flags 0x{:X} parms size {} native 0x{:X}", entry.type, entry.name,
              ue::FunctionFlagsOf(function), parmsSize, Rva(ue::NativeFuncOf(function)));

    bool fits = true;
    for (const ue::UField* field = ue::ChildrenOf(function); field; field = ue::NextOf(field)) {
        const std::int32_t offset = ue::OffsetOf(field);
        const std::int32_t size = ue::ElementSizeOf(field);
        log::Info("  param {} {} offset 0x{:X} size {} flags 0x{:X}", engine::ObjectName(field),
                  PropertyClassName(field), offset, size, ue::PropertyFlagsOf(field));
        fits = fits && size > 0 && offset >= 0 && offset + size <= parmsSize;
    }
    log::Info("  params fit in parms size {}", PassFail(fits));
    Expect(fits);
}

void Reflection()
{
    for (std::string_view name : symbols::kClasses) {
        const bool found = reflect::FindClass(name) != nullptr;
        log::Info("class {} {}", name, found ? "found" : "MISSING");
        Expect(found);
    }
    for (const Member& function : symbols::kFunctions) {
        DumpFunction(function);
    }
    for (const Member& entry : symbols::kProperties) {
        const ue::UProperty* property = reflect::FindProperty(reflect::FindClass(entry.type), entry.name);
        if (!property) {
            log::Error("property {}.{} MISSING", entry.type, entry.name);
            ++failures;
            continue;
        }
        log::Info("property {}.{} {} offset 0x{:X} size {}", entry.type, entry.name, PropertyClassName(property),
                  ue::OffsetOf(property), ue::ElementSizeOf(property));
    }
    for (const symbols::Path& entry : symbols::kPaths) {
        const auto offset = reflect::PathOffset(reflect::FindClass(entry.type), entry.path, entry.propertyClass);
        const std::string_view last = entry.path.back();
        if (!offset) {
            log::Error("property {}...{} MISSING", entry.type, last);
            ++failures;
            continue;
        }
        log::Info("property {}...{} {} offset 0x{:X}", entry.type, last, entry.propertyClass, *offset);
    }
}

void Enums()
{
    bool ok = true;
    for (const symbols::EnumCheck& check : symbols::kEnums) {
        ue::UFunction* function = reflect::FindFunction(reflect::FindClass(check.type), check.function);
        const ue::UProperty* param = reflect::FindProperty(function, check.param);
        const ue::UObject* enumObject =
            param && PropertyClassName(param) == names::kByteProperty ? ue::EnumOf(param) : nullptr;
        if (!enumObject) {
            log::Error("enum for {}.{} MISSING", check.function, check.param);
            ok = false;
            continue;
        }
        const std::int32_t count = ue::EnumCountOf(enumObject);
        log::Info("enum {} has {} entries", engine::ObjectName(enumObject), count);
        bool found = count > 0 && count < 256;
        for (std::int32_t i = 0; found && i < count; ++i) {
            const ue::EnumEntry entry = ue::EnumEntryOf(enumObject, i);
            log::Info("  {} = {}", engine::NameToString(entry.name), entry.value);
        }
        for (std::string_view name : check.entries) {
            found = found && reflect::EnumValue(enumObject, name).has_value();
        }
        ok = ok && found;
    }
    log::Info("layout UEnum.Names +0x{:X} {}", offsets::kEnumNames, PassFail(ok));
    Expect(ok);
}

void Section(const char* name, void (*section)())
{
    if (!xt::guard::Run(name, [section] { section(); })) {
        ++failures;
    }
}

}

bool EngineStarted()
{
    return engine::Ready() && reflect::FindInstance(reflect::FindClass(names::kGameEngine)) != nullptr;
}

bool Run()
{
    failures = 0;
    log::Info("selftest begin");
    Section("selftest patterns", Patterns);
    Section("selftest game thread", GameThread);
    if (engine::Ready()) {
        Section("selftest names", Names);
        Section("selftest objects", Objects);
        Section("selftest ProcessEvent", ProcessEvent);
        Section("selftest reflection", Reflection);
        Section("selftest UObject layout", [] { failures += selftest_layout::CheckObject(); });
        Section("selftest UStruct layout", [] { failures += selftest_layout::CheckStruct(); });
        Section("selftest UProperty layout", [] { failures += selftest_layout::CheckProperties(); });
        Section("selftest UFunction layout", [] { failures += selftest_layout::CheckFunction(); });
        Section("selftest enums", Enums);
    } else {
        log::Error("engine globals missing, the object checks are skipped");
        ++failures;
    }
    log::Info("selftest end, {} failed", failures);
    return failures == 0;
}

}
